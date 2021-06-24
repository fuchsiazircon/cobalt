// Copyright 2021 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

package privacy

import (
	"math"
	"reflect"
	"testing"
)

func TestConvolutionOfPair(t *testing.T) {
	distr1 := make(lossDistributionValue)
	distr1[0.0] = 1
	distr1[1.0] = 0
	distr1[2.0] = 0
	distr2 := make(lossDistributionValue)
	distr2[0.0] = 0
	distr2[1.0] = 1
	distr2[2.0] = 1
	result := roundDistribution(convolvePair(distr1, distr2, 0), 1)
	if result[0.0]/5.0 != 0.0 || result[1.0]/5.0 != 1 || result[2.0]/5.0 != 1.0 || result[3.0]/5.0 != 0.0 || result[4.0]/5.0 != 0.0 {
		t.Errorf("Incorrect result of convolution of a pair of distributions: expected [0:0 1:5 2:5 3:0 4:0], got %v", result)
	}
}

func TestConvolve1Time(t *testing.T) {
	distr1 := make(lossDistributionValue)
	distr1[0.0] = 1
	distr1[1.0] = 0
	result := roundDistribution(convolveKTimes(distr1, 1, 0), 1)
	if result[0.0]/2.0 != 1.0 || result[1.0]/2.0 != 0 {
		t.Errorf("Incorrect result of 1 convolution computation: expected [0:0 1:3 2:0], got %v", result)
	}
}

func TestConvolve3Times(t *testing.T) {
	distr1 := make(lossDistributionValue)
	distr1[0.0] = 1
	distr1[1.0] = 0
	distr1[2.0] = 2
	resultPair := convolvePair(distr1, distr1, 0)
	rescaledResultPair := rescaleDistribution(resultPair, 5)
	resultTriple := roundDistribution(convolvePair(rescaledResultPair, distr1, 0), 2)
	resultConvolve3Times := roundDistribution(convolveKTimes(distr1, 3, 0), 2)
	if !reflect.DeepEqual(resultTriple, resultConvolve3Times) {
		t.Errorf("Incorrect result of 3-convolution computation: expected %v, got %v", resultTriple, resultConvolve3Times)
	}
}

func TestRescaleDistribution(t *testing.T) {
	distr1 := make(lossDistributionValue)
	distr1[0.0] = 3
	distr1[1.0] = 2
	result := roundDistribution(rescaleDistribution(distr1, 2), 1)
	if result[0.0] != 1.5 || result[1.0] != 1 {
		t.Errorf("Incorrect result of rescaling of a distribution: expected [0:1.5 1:1], got %v", result)
	}
}

func TestCreatePLD(t *testing.T) {
	distrUpper := make(lossDistributionValue)
	distrUpper[1.0] = 0.2
	distrUpper[2.0] = 0.8
	distrLower := make(lossDistributionValue)
	distrLower[1.0] = 0.5
	distrLower[2.0] = 0.5
	result, resInfMass := generatePLD(distrUpper, distrLower, -50, 1e-4, true)
	roundedResult := roundDistribution(result, 1)
	if roundedResult[-9162.0] != 0.2 || roundedResult[4701.0] != 0.8 {
		t.Errorf("Incorrect result of PLD generation: expected [-9162.0:0.2 4701.0:0.8] got %v", roundedResult)
	}
	if resInfMass != 0.0 {
		t.Errorf("Incorrect result of PLD generation: expected infinite mass 0.0 got %f", resInfMass)
	}
}

func TestComposePLDs(t *testing.T) {
	pld1 := make(lossDistributionValue)
	pld1[0] = 0.05
	pld1[1] = 0.7
	pld1[2] = 0.15
	infMass1 := 0.1
	pld2 := make(lossDistributionValue)
	pld2[0] = 0.2
	pld2[1] = 0.65
	pld2[2] = 0.10
	infMass2 := 0.05
	result, resInfMass := computePLDComposition(pld1, pld2, 0.03, infMass1, infMass2, true)
	rescaledResult := roundDistribution(rescaleDistribution(result, float64(len(result))), 2)
	if rescaledResult[0] != 0.01 || rescaledResult[1] != 0.17 || rescaledResult[2] != 0.49 || rescaledResult[3] != 0.17 || rescaledResult[4] != 0.02 {
		t.Errorf("Incorrect result of PLD product: expected [0.0:0.01, 1.0:0.17, 2.0:0.49, 3.0:0.17, 4.0:0.02] got %v", rescaledResult)
	}
	if math.Round(resInfMass*1000)/1000 != 0.175 {
		t.Errorf("Incorrect result of PLD product: expected infinite mass 0.175 got %f", resInfMass)
	}
}
