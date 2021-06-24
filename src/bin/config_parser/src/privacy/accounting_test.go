// Copyright 2021 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

package privacy

import (
	"math"
	"testing"
)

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

func TestConvolutionOfPair(t *testing.T) {
	distr1 := make(ProbabilityMassFunction)
	distr1[0.0] = 1
	distr1[1.0] = 0
	distr1[2.0] = 0
	distr2 := make(ProbabilityMassFunction)
	distr2[0.0] = 0
	distr2[1.0] = 1
	distr2[2.0] = 1
	result := roundDistribution(ConvolvePair(distr1, distr2, 1, 0), 1)
	if result[0.0] != 0.0 || result[1.0] != 1 || result[2.0] != 1.0 || result[3.0] != 0.0 || result[4.0] != 0.0 {
		t.Errorf("Incorrect result of convolution of a pair of distributions: expected [0:0 1:5 2:5 3:0 4:0], got %v", result)
	}
}

func TestConvolve1Time(t *testing.T) {
	distr1 := make(ProbabilityMassFunction)
	distr1[0.0] = 1
	distr1[1.0] = 0
	result := roundDistribution(ConvolveKTimes(distr1, 1, 1, 0), 1)
	if result[0.0] != 1.0 || result[1.0] != 0 {
		t.Errorf("Incorrect result of 1 convolution computation: expected [0:0 1:3 2:0], got %v", result)
	}
}

func TestConvolve3Times(t *testing.T) {
	distr1 := make(ProbabilityMassFunction)
	distr1[0.0] = 1
	distr1[1.0] = 0
	distr1[2.0] = 2
	resultPair := ConvolvePair(distr1, distr1, 0.01, 0)
	resultTriple := roundDistribution(ConvolvePair(resultPair, distr1, 0.01, 0), 2)
	resultConvolve3Times := roundDistribution(ConvolveKTimes(distr1, 3, 0.01, 0), 2)
	if !deepEqualWithError(resultTriple, resultConvolve3Times, 1e-10) {
		t.Errorf("Incorrect result of 3-convolution computation: expected %v, got %v", resultTriple, resultConvolve3Times)
	}
}

func TestComputeKConvolutionTruncationParams(t *testing.T) {
	distrArray := make([]float64, 3)
	distrArray[0] = 0.1
	distrArray[1] = 0.4
	distrArray[2] = 0.5
	minBound, maxBound := computeTruncationValueBoundsForKConvolution(distrArray, 3, 0.5)
	if minBound != 2.0 || maxBound != 6.0 {
		t.Errorf("Incorrect result of computation truncation parameters for KConvolution: expected 2.0 and 6.0, got %d and %d", minBound, maxBound)
	}
}

func TestRescaleFFTArray(t *testing.T) {
	distr := make([]float64, 2)
	distr[0] = 3
	distr[1] = 2
	result := rescaleFFTArray(distr, float64(len(distr)))
	if result[0] != 1.5 || result[1] != 1 {
		t.Errorf("Incorrect result of rescaling of a distribution: expected [0:1.5 1:1], got %v", result)
	}
}

func TestCreatePLD(t *testing.T) {
	distrUpper := make(ProbabilityMassFunction)
	distrUpper[1.0] = 0.2
	distrUpper[2.0] = 0.8
	distrLower := make(ProbabilityMassFunction)
	distrLower[1.0] = 0.5
	distrLower[2.0] = 0.5
	result, _ := GeneratePLD(distrUpper, distrLower, -50, 1e-4, true)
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
		pessimisticEstimation: true,
		truncatedMass:         0.005}
	pld2 := PrivacyLossDistribution{
		discretization:        0.01,
		InfiniteMass:          infMass2,
		PMF:                   pmf2,
		pessimisticEstimation: true,
		truncatedMass:         0.05}
	result, _ := ComputePLDCompositionOfPair(pld1, pld2, 0.005)
	rescaledResult := roundDistribution(result.PMF, 2)
	if rescaledResult[0] != 0.01 || rescaledResult[1] != 0.17 || rescaledResult[2] != 0.49 || rescaledResult[3] != 0.17 || rescaledResult[4] != 0.02 {
		t.Errorf("Incorrect result of PLD product: expected [0.0:0.01, 1.0:0.17, 2.0:0.49, 3.0:0.17, 4.0:0.02] got %v", rescaledResult)
	}
	if math.Round(result.InfiniteMass*1000)/1000 != 0.15 {
		t.Errorf("Incorrect result of PLD product: expected infinite mass 0.15 got %f", result.InfiniteMass)
	}
}
