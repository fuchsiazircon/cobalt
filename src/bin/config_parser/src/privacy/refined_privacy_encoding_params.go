// Copyright 2021 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

package privacy

 import "math"
 import "fmt"
 import "sort"

// getPMFBinomialDistribution computes a PMF of a Binomial distribution with a truncation of a tail mass
// We compute the probability of each outcome using the recurrent formula for computing probability of each outcome k as follows:
// Bin(n,k) := Bin(n,k-1) * p * (n+1-k) / k(1-p)
// Bin(n,0) := (1-p)^n
func getPMFBinomialDistribution(n uint, p float64, truncatedTailMass float64) (ProbabilityMassFunction, error) {
  pmf := make([]float64, n + 1)
  pmfDistr := make(ProbabilityMassFunction)
  pmf[0] = math.Pow(1-p, float64(n))
  if pmf[0] < 0 || pmf[0] > 1 {
    return nil, fmt.Errorf("Invalid value of a probability of getting %d-thvalue of Binomial Distribution. Expected probability in range [0,1], got: %f", 0, pmf[0])
  }
  for i := 1; i <= int(n); i++ {
    pmf[i] = pmf[i-1] * p * (float64(n) + float64(1 - i)) / (float64(i) * (1-p))
    if pmf[i] < 0 || pmf[i] > 1 {
      return nil, fmt.Errorf("Invalid value of a probability of getting %d-thvalue of Binomial Distribution. Expected probability in range [0,1], got: %f", i, pmf[i])
    }
  }

  minBound, maxBound := computeTruncationValueBounds(pmf, truncatedTailMass)
  for i := range pmf {
    if i < minBound || i > maxBound {
      pmf[i] = 0
    }
    pmfDistr[float64(i)] = pmf[i]
  }

  return pmfDistr, nil
}

// getPMFShiftedBinomialDistribution computes a PMF of a distribution D_{n,1,p}=Bin(1,1-p) +* Bin(n-1,p), where +* denotes a convolution
// We compute this convolution directly without extra calls to Convolution computation using FFT, as it is fairly simple
func getPMFShiftedBinomialDistribution(n uint, p float64, truncatedTailMass float64) (ProbabilityMassFunction, error) {
  pmfShifted := make([]float64, n + 1)
  pmfBinomial := make([]float64, n + 1)
  if p < 0 || p > 1 {
    return nil, fmt.Errorf("Invalid value of probability parameter p: value should be in the [0,1]-interval, got: %f", p)
  }
  pmfBinomial[0] = math.Pow(1-p, float64(n-1))
  if pmfBinomial[0] < 0 || pmfBinomial[0] > 1 {
    return nil, fmt.Errorf("Invalid value of a probability of getting %d-th value of Binomial distribution. Expected probability in range [0,1], got: %f", 0, pmfBinomial[0])
  }
  pmfShifted[0] = pmfBinomial[0] * p
  for i := 1; i <= int(n); i++ {
    pmfBinomial[i] = pmfBinomial[i - 1] * p * (float64(n) - float64(i))/ (float64(i) * (1 - p))
    pmfShifted[i] = (1 - p) * pmfBinomial[i - 1]
    if i < int(n) {
      pmfShifted[i] += p * pmfBinomial[i]
    }
    if pmfShifted[i] < 0 || pmfShifted[i] > 1 {
      return nil, fmt.Errorf("Invalid value of a probability of getting %d-th value of a shifted distribution. Expected probability in range [0,1], got: %f", i, pmfShifted[i])
    }
  }

  pmfShiftedDistr := make(ProbabilityMassFunction)
  minBound, maxBound := computeTruncationValueBounds(pmfShifted, truncatedTailMass)
  for i := range pmfShifted {
    if i < minBound || i > maxBound {
      pmfShifted[i] = 0
    }
    pmfShiftedDistr[float64(i)] = pmfShifted[i]
  }

  return pmfShiftedDistr, nil
}

// getPrivacyLossDistribution computes a privacy loss distribution of the distribution from Lemma 5 in go/private-histogram-aggregation.
// First, we generate two Binomial distributions, throwing away all values that have mass < truncatedMass/2*sparsity.
// Then we compute two PLDs that correspond to PLD between these two Bin distributions.
// Then we compute convolution of a cross product of these PLDs, getting a PLD of a cross-product distribution.
// Anf finally, we compute k-times-cross-product-convolution of this PLD, getting a PLD of the distribution from Lemma 5.
func getPrivacyLossDistribution(population uint, sparsity uint64, p float64, truncatedMass float64, discretization float64) (*PrivacyLossDistribution, error) {
  // Compute a mass we will truncated from each of the distribution we are composing.
  // Overall we compose 4 * sparsity one-dimensional distributions.
  truncatedTailMass := truncatedMass / (2 * float64(sparsity))

  pmfBinomial, err := getPMFBinomialDistribution(population, p, truncatedTailMass)
  if err != nil {
    return nil, err
  }

  pmfShiftedBinomial, err := getPMFShiftedBinomialDistribution(population, p, truncatedTailMass)
  if err != nil {
    return nil, err
  }

  loggedTruncatedPldMass := -20.0
  // Here we are switching from PMF of a simple distribution to PMF of PLD.
  // Note that here we truncate all values with very small probabilities, and this value is independent
  // from the original truncation bound.
  pldFirst := generatePLD(pmfBinomial, pmfShiftedBinomial, loggedTruncatedPldMass, discretization, true)

  // DEBUG:
  if pldFirst.pmf[math.Inf(+1)] == 1 {
    return nil, fmt.Errorf("pldFirst is %v", pldFirst)
  }

  pldSecond := generatePLD(pmfShiftedBinomial, pmfBinomial, loggedTruncatedPldMass, discretization, true)
  // DEBUG:
  if pldSecond.pmf[math.Inf(+1)] == 1 {
    return nil, fmt.Errorf("pldSecond is %v", pldSecond)
  }

  compositionTailTruncation := 1e-8
  pldOfCompositionOfPair, err := composeHeterogeneousPLD(pldFirst, pldSecond, compositionTailTruncation)
  if err != nil {
    return nil, err
  }
  // DEBUG:
  if pldOfCompositionOfPair.pmf[math.Inf(+1)] == 1 {
    return nil, fmt.Errorf("pldOfCompositionOfPair is %v", pldOfCompositionOfPair)
  }

  pldFinal, err := composeHomogeneousPLD(pldOfCompositionOfPair, sparsity, compositionTailTruncation)
  if err != nil {
    return nil, err
  }
  // DEBUG:
  if pldFinal.pmf[math.Inf(+1)] == 1 {
    return nil, fmt.Errorf("pldFinal is %v", pldFinal)
  }

	return pldFinal, nil
}

// getDeltaForLossDistribution computes a lower bound on a delta, such that all deltas greater than
// this bound + truncatedMass guarantee that the encoding with bit-flip-probability p satisfy (eps,delta)-DP.
// These computations are based on Observsation 2 in supplementary material
// https://github.com/google/differential-privacy/blob/main/common_docs/Privacy_Loss_Distributions.pdf
func (pld *PrivacyLossDistribution) getDeltaForLossDistribution(eps float64) float64 {
	divergence := pld.infiniteMass
	for value, prob := range pld.pmf {
    undiscrValue := value * pld.discretization
    // Following Observation 2 we consider only positive values of (1-e^{eps-undiscrValue})
    if undiscrValue > eps && prob > 0 {
      divergence += (1 - math.Exp(eps - undiscrValue)) * prob
		}
	}
	return divergence
}

// checkPrivacy checks whether a divergence of two distributions is at most delta
func checkPrivacy(eps float64, population uint64, sparsity uint64, delta float64, p float64) (bool, error) {
	// As we cannot efficiently compute exact bound for large values of population and sparsity, we compute an approximate bound.
  // To get an approximate bound we ignore and truncate from the distribution values that have very small probabilities.
	// 0.001 is some constant = fraction of probability mass that is far from the expected value
	truncatedMass := 0.001 * delta

  // Discretization affects the accuracy of the computed PLD, as it defines in which range we assign mass of all values in the range
  // to one of the values in this range. If discretization is small, then we loose accuracy of PLD values.
  // The smaller discretization is, the bigger is a number of distinct values in the distribution,
  // hence we spend more times on various operations on such distribution.
  discretization := 0.001
	pld, err := getPrivacyLossDistribution(uint(population), sparsity, p, truncatedMass, discretization)
  if err != nil {
    return false, err
  }
  return pld.getDeltaForLossDistribution(eps) + truncatedMass <= delta, err
}

// findOptimalBitFlipProbability computes the minimal value of bit-flip-probability
// that guaranties (eps,delta)-DP for an encoding with population 0-1 values with such sparsity.
// If delta set to be negative, the function uses the default value of delta = 1/population.
func findOptimalBitFlipProbability(eps float64, delta float64, population uint64, sparsity uint64, increment float64) (float64, error) {
	// First we set delta=1/population
	// Then for the fixed eps, delta, population, and sparsity
	// we run binary search to find bitFlipProb p such that Div_eps(Dist1 || Dist2) <= delta
	// the check of the inequality is a separate function
  if delta < 0 {
    delta = 1 / float64(population)
  }

  // Need to find the smallest value of p between 0 and 0.5 such that checkPrivacy for the eps, delta,
  // sparsity, and population sizes on this p returns true. For that we use binary search on integer values from 0 to 0.5 / increment.
  maxIntValueForBinarySearch := int(math.Ceil(0.5 / increment)) + 1

  // Helper function for the binary search.
  checkPrivacyForFixedParams := func(index int) bool {
      prob := float64(index) * increment
      isPrivate, err := checkPrivacy(eps, population, sparsity, delta, prob)
      if err != nil {
        return false
      }
      return isPrivate
  }

  p := sort.Search(maxIntValueForBinarySearch, checkPrivacyForFixedParams)

	return float64(p) * increment, nil
}
