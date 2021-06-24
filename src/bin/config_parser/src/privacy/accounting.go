// Copyright 2021 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

package privacy

import (
	"gonum.org/v1/gonum/dsp/fourier"
	"math"
	"math/cmplx"
)

type lossDistributionValue map[float64]float64

func computeTruncationValueBounds(distrArray []float64, truncatedMass float64) (int, int) {
	var maxBound int
	sum := 0.0
	minBound := 0
	for i, value := range distrArray {
		if (sum + value) <= (truncatedMass / 2) {
			minBound = i + 1
			sum += value
		} else {
			break
		}
	}

	sum = 0
	for maxBound = len(distrArray) - 1; maxBound >= 0; maxBound-- {
		if (sum + distrArray[maxBound]) <= (truncatedMass / 2) {
			sum += distrArray[maxBound]
		} else {
			break
		}
	}
	return minBound, maxBound
}

// roundDistribution: rounds all probabilities in the distribution to the precision parameter
func roundDistribution(distr lossDistributionValue, precision float64) lossDistributionValue {
	multiplier := math.Pow(10, precision)
	result := make(lossDistributionValue)
	for key, value := range distr {
		result[key] = math.Round(value*multiplier) / multiplier
	}
	return result
}

// maxkeyValue: finds maximal value of the key in a map. Probably can be changed to a standard go-library call
func maxKeyValue(distr lossDistributionValue) float64 {
	var max float64 = 0.0
	for key := range distr {
		if key > max {
			max = key
		}
	}
	return max
}

// minKeyValue: finds minimal value of the key in a map. Probably can be changed to a standard go-library call
func minKeyValue(distr lossDistributionValue) float64 {
	var min float64 = math.MaxFloat64
	for key := range distr {
		if key < min {
			min = key
		}
	}
	return min
}

// rescaleDistribution: divide all probabilities in the distribution by the scale
// Required as forward FFT followed by reverse FFT return values multiplied by the size of the distribution (# elements in it)
func rescaleFFTArray(array []float64, scale float64) []float64 {
	result := make([]float64, len(array))
	for i, value := range array {
		result[i] = value / scale
	}
	return result
}

// convertMapToShiftedArray: discretize key-value pairs to integer keys and shift them so the minimal value has 0 index in the array
// If we have distribution with only positive values, then this shifting makes the array smaller, hence makea the computation faster
func convertMapToShiftedArray(distr lossDistributionValue, discretization float64, size int64) ([]float64, float64) {
	result := make([]float64, size)
	minKey := minKeyValue(distr)
	for key := range distr {
		result[int64((key - minKey) / discretization)] = distr[key]
	}
	return result, minKey
}

// convolvePair: convolution of two discrete distributions ((mu1 * mu2)(g) = \sum_{h in G} mu1(h)mu2(g-h)), computed using FFT
// Convolution computation is required for PLD computations: first we construct two PLDs, then, by the properties that PLD of a product is a convolution of PLDs
// compute a final PLD as a convolution of two PLDs
func convolvePair(distr1, distr2 lossDistributionValue, discretization, truncatedMass float64) lossDistributionValue {
	var finalArray []float64 = nil

	// To get smaller arrays corresponding to the distributions we shift all values to the smallest value in each array
//	minValue1 := minKeyValue(distr1)
	//minValue2 := minKeyValue(distr2)
	finalArrayLength := int64(math.Round((maxKeyValue(distr1) + maxKeyValue(distr2) + 1 - minKeyValue(distr1) - minKeyValue(distr2)) / discretization))

	distrArray1, shift1 := convertMapToShiftedArray(distr1, discretization, finalArrayLength)
	distrArray2, shift2 := convertMapToShiftedArray(distr2, discretization, finalArrayLength)

	fft1 := fourier.NewFFT(int(finalArrayLength))
	fft2 := fourier.NewFFT(int(finalArrayLength))
	fft3 := fourier.NewFFT(int(finalArrayLength))
	coeff1 := fft1.Coefficients(nil, distrArray1)
	coeff2 := fft2.Coefficients(nil, distrArray2)

	for i := range coeff1 {
		coeff1[i] = coeff1[i] * coeff2[i]
	}

	reverseFft := fft3.Sequence(finalArray, coeff1)
	rescaledResultArray := rescaleFFTArray(reverseFft, float64(len(reverseFft)))

	// compute distribution tails and then truncate corresponding values from the final distribution
	minNotTruncatedValue, maxNotTruncatedValue := computeTruncationValueBounds(rescaledResultArray, truncatedMass)

	resultDistr := make(lossDistributionValue)
	for i := minNotTruncatedValue; i <= maxNotTruncatedValue; i++ {
		if rescaledResultArray[i] > 0 {
			resultDistr[float64(i) * discretization + shift1 + shift2] = rescaledResultArray[i]
		}
	}
	return resultDistr
}

// computeTruncationValueBoundsForKConvolution: compute elements in the head and in the tail of the array
// that correspond to tails of the distribution with overall mass at most truncatedMass
// we use the bound (5) from the supplementary materials:
// https://github.com/google/differential-privacy/blob/main/common_docs/Privacy_Loss_Distributions.pdf
func computeTruncationValueBoundsForKConvolution(distrArray []float64, degree int64, truncatedMass float64) (int64, int64) {
	arraySize := len(distrArray)
	upperBound := (float64(arraySize) - 1) * float64(degree)
	lowerBound := 0.0
	// TODO: clarify why we use such order values
	for order := -20; order <= 20; order++ {
		if order == 0 {
			continue
		}
		rescaledOrder := float64(order) / float64(arraySize)
		// to compute moment-generating function we compute corresponding moment (expectation of e^{o*t})
		momentValue := 0.0
		for value, prob := range distrArray {
			momentValue += math.Exp(float64(value) * rescaledOrder) * prob
		}

		// compute bound from (5) in the supplementary material
		bound := (float64(degree) * math.Log(momentValue) + math.Log(2.0 / truncatedMass)) / rescaledOrder
		if order > 0 {
			upperBound = math.Min(upperBound, math.Ceil(bound))
		} else if order < 0 {
			lowerBound = math.Max(lowerBound, math.Floor(bound))
		}
	}
	return int64(lowerBound), int64(upperBound)
}

// K-times repeated convolution of one discrete distributions with itself. Computed using FFT
// Used to compute a PLD of mu^k, as it is a k-degree convolution of PLD of mu
func convolveKTimes(distr lossDistributionValue, degree int64, discretization, truncatedMass float64) lossDistributionValue {
	var finalArray []float64 = nil

	tempArrayLength := int64(math.Ceil((maxKeyValue(distr) - minKeyValue(distr) + 1)) / discretization)
	tempDistrArray, _ := convertMapToShiftedArray(distr, discretization, tempArrayLength)
	minBound, maxBound := computeTruncationValueBoundsForKConvolution(tempDistrArray, degree, truncatedMass)

	finalArrayLength := int64(math.Max(float64(maxBound - minBound + 1), float64(maxKeyValue(distr) - minKeyValue(distr) + 1) * float64(degree) / discretization))
	distrArray, shift := convertMapToShiftedArray(distr, discretization, finalArrayLength)

	fft := fourier.NewFFT(len(distrArray))
	fft3 := fourier.NewFFT(len(distrArray))
	coeff := fft.Coefficients(nil, distrArray)

	for i := range coeff {
		coeff[i] = cmplx.Pow(coeff[i], complex(float64(degree), 0))
	}

	reverseFft := fft3.Sequence(finalArray, coeff)
	rescaledResultArray := rescaleFFTArray(reverseFft, float64(len(reverseFft)))

	resultDistr := make(lossDistributionValue)
	for i := minBound; i <= maxBound; i++ {
		if rescaledResultArray[i] > 0 {
			resultDistr[float64(i) * discretization + float64(degree) * shift] = rescaledResultArray[i - minBound]
		}
	}
	return resultDistr
}

// Generate privacy loss distribution (PLD) of two distributions
// PLD_{D1/D2}(y) = \sum_{o: y = ln{D1(o)/D2(o)} D1(o). In other words we compute the probability of the significant difference between
// the probabilities of the same outputs in the distributions.
// We refer to upperDistr to be distribution in the numerator, and lowerDistr is distribution in the denominator
func generatePLD(upperDistr, lowerDistr lossDistributionValue, massTruncationBound, discretizationInterval float64, pessimistic bool) (lossDistributionValue, float64) {
	var infMass float64 = 0.0
	var roundedValue float64
	// If for output O probability of output of upper_distr is non-zero,
	// but it is zero for the lower distribution, then log(upper_dist(O)/lower_distr(O))=inf.
	// Hence we need to add mass of upper_dist(O) to the infinite mass
	pld := make(lossDistributionValue)
	for value, prob := range upperDistr {
		if prob > 0 && lowerDistr[value] == 0 {
			infMass += upperDistr[value]
		}
	}

	// Compute probability of non-infinite values in PLD
	// discretization is important here, so we will not have problems with keys
	for value := range lowerDistr {
		if upperDistr[value] != 0 {
			// Values in the support of PLD are of the form ln{upperDistr(o)/lowerDistr(o)} for output o in support of upperDistr
			loggedLowerMass := math.Log(lowerDistr[value])
			loggedUpperMass := math.Log(upperDistr[value])
			// Check that this value is large enough, so we should care about it in current estimation
			// If it is small, but we compute pessimistic bound, we do not ignore this mass and add it to infinity_mass
			if loggedUpperMass > massTruncationBound {
				plsValue := loggedUpperMass - loggedLowerMass
				pld[plsValue] += upperDistr[value]
			} else if pessimistic {
				infMass += upperDistr[value]
			}
		}
		// when we increase an infinity mass by probability of the truncated outcome
	}

	// As now we have floating numbers as keys, we have discretization problem, so we do some rounding
	roundedPld := make(lossDistributionValue)
	for value, prob := range pld {
		// Depending on the optimistic or pessimistic estimate we round to floor or ceiling
		// When we round the probability up, we overestimate a mass of values in PLD
		// otherwise we underestimate it.
		if pessimistic {
			roundedValue = math.Ceil(value / float64(discretizationInterval))
		} else {
			roundedValue = math.Floor(value / float64(discretizationInterval))
		}
		roundedPld[roundedValue] += prob
	}

	return roundedPld, infMass
}

// TODO check what to do with optimistic bound
// Compute PLS of a cross product of two distributions based on PLDs of each of the distributions
func computePLDSelfComposition(distr lossDistributionValue, degree int64, discretization, truncatedMass, infiniteMass float64, pessimistic bool) (lossDistributionValue, float64) {
	newInfiniteMass := 1 - math.Pow(1-infiniteMass, float64(degree))
	// Currently truncation supported only for pessimistic bound computation
	if pessimistic {
		return convolveKTimes(distr, degree, discretization, truncatedMass), newInfiniteMass + truncatedMass
	}
	// Need to return error for case of pessimistic bound
	return convolveKTimes(distr, degree, discretization, 0.0), newInfiniteMass
}

// TODO add class of PLD to store discretization and estimation types
// Compute PLS of a cross product of two distributions based on PLDs of each of the distributions
func computePLDComposition(distr1, distr2 lossDistributionValue, discretization, truncatedMass, infiniteMass1, infiniteMass2 float64, pessimistic bool) (lossDistributionValue, float64) {
	// side note: probably it is better to add infinite mass to lossDistr type
	// we compute new infinite mass, based on a formula of a probability of two non-independent events
	newInfiniteMass := infiniteMass1 + infiniteMass2 - infiniteMass1*infiniteMass2
	if pessimistic {
		newInfiniteMass += truncatedMass
	}
	return convolvePair(distr1, distr2, discretization, truncatedMass), newInfiniteMass
}
