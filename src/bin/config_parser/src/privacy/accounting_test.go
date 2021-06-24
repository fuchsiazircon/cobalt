// Copyright 2021 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

package privacy

import (
	"math"
	"testing"
)

// deepEqualWithError compares two maps that define distributions
// such that for each value corresponding probabilities are compared up to additive error, defined by error parameter.
func deepEqualWithError(distr1, distr2 ProbabilityMassFunction, error float64) bool {
	for key, value := range distr1 {
		if math.Abs(value-distr2[key]) > error {
			return false
		}
	}
	for key, value := range distr2 {
		if math.Abs(value-distr1[key]) > error {
			return false
		}
	}
	return true
}

// roundDistribution for an input probability mass function (PMF) and precition parameter rounds all probabilities in the distribution to the precision parameter
func roundDistribution(distr ProbabilityMassFunction, precision float64) ProbabilityMassFunction {
	multiplier := math.Pow(10, precision)
	result := make(ProbabilityMassFunction)
	for key, value := range distr {
		roundedValue := math.Round(value*multiplier) / multiplier
		if roundedValue > 0 {
			result[key] = roundedValue
		}
	}
	return result
}

// roundDistribution for an input probability mass function (PMF) and precition parameter rounds all probabilities in the distribution to the precision parameter
func roundDistributionsKey(distr ProbabilityMassFunction, precision float64) ProbabilityMassFunction {
	multiplier := math.Pow(10, precision)
	result := make(ProbabilityMassFunction)
	for key, value := range distr {
		roundedKey := math.Ceil(key*multiplier) / multiplier
		result[roundedKey] += value
	}
	return result
}

func TestConvolutionOfPair(t *testing.T) {
	distr1 := make(ProbabilityMassFunction)
	distr1[0.0] = 1
	distr1[1.0] = 0
	distr1[2.0] = 0
	distr2 := make(ProbabilityMassFunction)
	distr2[0.0] = 0
	distr2[1.0] = 1
	distr2[2.0] = 1
	result, err := ConvolveHeterogeneousDistributions(distr1, distr2, 0)
	if err != nil {
		t.Errorf("ConvolveHeterogeneousDistributions returned error: %s", err.Error())
	}
	result = roundDistribution(result, 1)
	if result[0.0] != 0.0 || result[1.0] != 1 || result[2.0] != 1.0 || result[3.0] != 0.0 || result[4.0] != 0.0 {
		t.Errorf("Incorrect result of convolution of a pair of distributions: expected [0:0 1:5 2:5 3:0 4:0], got %v", result)
	}
}

func TestConvolve1Time(t *testing.T) {
	distr1 := make(ProbabilityMassFunction)
	distr1[0.0] = 1
	distr1[1.0] = 0
	result, _ := ConvolveHomogeneousDistributions(distr1, 1, 0)
	result = roundDistribution(result, 1)
	if result[0.0] != 1.0 || result[1.0] != 0 {
		t.Errorf("Incorrect result of 1 convolution computation: expected [0:1 1:0], got %v", result)
	}
}

func TestConvolve3Times(t *testing.T) {
	distr1 := make(ProbabilityMassFunction)
	distr1[0.0] = 1
	distr1[1.0] = 0
	distr1[2.0] = 2
	resultPair, _ := ConvolveHeterogeneousDistributions(distr1, distr1, 0)
	resultTriple, _ := ConvolveHeterogeneousDistributions(resultPair, distr1, 0)
	resultTriple = roundDistribution(resultTriple, 2)
	resultConvolve3Times, _ := ConvolveHomogeneousDistributions(distr1, 3, 0)
	resultConvolve3Times = roundDistribution(resultConvolve3Times, 2)
	if !deepEqualWithError(resultTriple, resultConvolve3Times, 1e-10) {
		t.Errorf("Incorrect result of 3-convolution computation: expected %v, got %v", resultTriple, resultConvolve3Times)
	}
}

func TestComputeKConvolutionTruncationParams(t *testing.T) {
	distrArray := make([]float64, 3)
	distrArray[0] = 0.1
	distrArray[1] = 0.4
	distrArray[2] = 0.5
	minBound, maxBound := computeTruncationValueBoundsForHomogeneousConvolution(distrArray, 3, 0.5)
	if minBound != 2.0 || maxBound != 6.0 {
		t.Errorf("Incorrect result of computation truncation parameters for KConvolution: expected 2.0 and 6.0, got %d and %d", minBound, maxBound)
	}
}

func TestRescaleFFTArray(t *testing.T) {
	distr := make([]float64, 2)
	distr[0] = 3
	distr[1] = 2
	result := rescaleFFTArray(distr)
	if result[0] != 1.5 || result[1] != 1 {
		t.Errorf("Incorrect result of rescaling of a distribution: expected [0:1.5 1:1], got %v", result)
	}
}

func TestGeneratePLD(t *testing.T) {
	distrUpper := make(ProbabilityMassFunction)
	distrUpper[1.0] = 0.2
	distrUpper[2.0] = 0.8
	distrLower := make(ProbabilityMassFunction)
	distrLower[1.0] = 0.5
	distrLower[2.0] = 0.5
	result := GeneratePLD(distrUpper, distrLower, -50, 1e-4, true)
	roundedResult := roundDistribution(result.PMF, 1)
	if roundedResult[-9162.0] != 0.2 || roundedResult[4701.0] != 0.8 {
		t.Errorf("Incorrect result of PLD generation: expected [-9162.0:0.2 4701.0:0.8] got %v", roundedResult)
	}
	if result.InfiniteMass != 0.0 {
		t.Errorf("Incorrect result of PLD generation: expected infinite mass 0.0 got %f", result.InfiniteMass)
	}
}

func TestComposePLDs(t *testing.T) {
	pmf1 := make(ProbabilityMassFunction)
	pmf1[0] = 0.05
	pmf1[1] = 0.7
	pmf1[2] = 0.15
	infMass1 := 0.1
	pmf2 := make(ProbabilityMassFunction)
	pmf2[0] = 0.2
	pmf2[1] = 0.65
	pmf2[2] = 0.1
	infMass2 := 0.05
	pld1 := PrivacyLossDistribution{
		discretization:        0.01,
		InfiniteMass:          infMass1,
		PMF:                   pmf1,
		pessimisticEstimation: true}
	pld2 := PrivacyLossDistribution{
		discretization:        0.01,
		InfiniteMass:          infMass2,
		PMF:                   pmf2,
		pessimisticEstimation: true}
	result, _ := ComposeHeterogeneousPLD(&pld1, &pld2, 0.005)
	rescaledResult := roundDistribution(result.PMF, 2)
	if rescaledResult[0] != 0.01 || rescaledResult[1] != 0.17 || rescaledResult[2] != 0.49 || rescaledResult[3] != 0.17 || rescaledResult[4] != 0.01 {
		t.Errorf("Incorrect result of PLD product: expected [0.0:0.01, 1.0:0.17, 2.0:0.49, 3.0:0.17, 4.0:0.01] got %v", rescaledResult)
	}
	if math.Round(result.InfiniteMass*1000)/1000 != 0.15 {
		t.Errorf("Incorrect result of PLD product: expected infinite mass 0.15 got %f", result.InfiniteMass)
	}
}

func TestSelfCompositionWithTailTruncation(t *testing.T) {
	pmf := make(ProbabilityMassFunction)
	pmf[0] = 0.05
	pmf[1] = 0.7
	pmf[2] = 0.15
	infMass := 0.1
	pld := PrivacyLossDistribution{
		discretization:        0.1,
		InfiniteMass:          infMass,
		PMF:                   pmf,
		pessimisticEstimation: true}
	result, _ := ComposeHomogeneousPLD(&pld, 4, 0.00)
	rescaledResult := roundDistribution(result.PMF, 4)

	tailTruncation := 0.001
	resultWithTruncation, _ := ComposeHomogeneousPLD(&pld, 4, tailTruncation)
	rescaledResultWithTruncation := roundDistribution(resultWithTruncation.PMF, 4)

	if !deepEqualWithError(rescaledResult, rescaledResultWithTruncation, 0.001) {
		t.Errorf("Incorrect result of PLD self-composition with tail-mass truncation: expected %v, got %v", rescaledResult, rescaledResultWithTruncation)
	}
	if math.Round(result.InfiniteMass*1000)/1000+tailTruncation != math.Round(resultWithTruncation.InfiniteMass*1000)/1000 {
		t.Errorf("Incorrect result of PLD self-composition with tail-mass truncation: expected infinite mass %f got %f", result.InfiniteMass+tailTruncation, resultWithTruncation.InfiniteMass)
	}
}

func TestPLDSelfCompostition(t *testing.T) {
	pmf := make(ProbabilityMassFunction)
	pmf[0] = 0.05
	pmf[1] = 0.7
	pmf[2] = 0.15
	infMass := 0.1
	pld := PrivacyLossDistribution{
		discretization:        0.1,
		InfiniteMass:          infMass,
		PMF:                   pmf,
		pessimisticEstimation: true}
	resultPair, _ := ComposeHeterogeneousPLD(&pld, &pld, 0.001)
	rescaledResultPair := roundDistribution(resultPair.PMF, 4)

	resultSelfComp, _ := ComposeHomogeneousPLD(&pld, 2, 0.001)
	rescaledResultSelfComp := roundDistribution(resultSelfComp.PMF, 4)

	if !deepEqualWithError(rescaledResultPair, rescaledResultSelfComp, 0.001) {
		t.Errorf("Incorrect result of PLD self-composition: expected %v, got %v", rescaledResultPair, rescaledResultSelfComp)
	}
	if math.Round(resultSelfComp.InfiniteMass*1000)/1000 != math.Round(resultPair.InfiniteMass*1000)/1000 {
		t.Errorf("Incorrect result of PLD self-composition: expected infinite mass %f got %f", resultPair.InfiniteMass, resultSelfComp.InfiniteMass)
	}
}
