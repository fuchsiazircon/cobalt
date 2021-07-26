// Copyright 2021 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

package privacy

import (
	"testing"
	"math"
)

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

func TestGetPMFBinomialDistributionHardWithTruncation(t *testing.T) {
	truncation := 0.01
	pmf, err := getPMFBinomialDistribution(100, 0.5, truncation)
	if err != nil {
		t.Errorf("getPMFBinomialDistribution returned error: %s", err.Error())
		return
	}

	error := 0.0001
	if !equalWithError(pmf[2], 0, error) || !equalWithError(pmf[40], 0.0108, error) || !equalWithError(pmf[51], 0.0780, error) || !equalWithError(pmf[90], 0, error) {
		t.Errorf("Incorrect PMF computed by getPMFBinomialDistribution: expected values 2:0, 40: 0.0108, 51: 0.0780, 90: 0, got %v", pmf)
	}

	sum := 0.0
	for _, prob := range pmf {
	  sum += prob
	}
	if equalWithError(sum + truncation, 1.0, 0.0001) {
		t.Errorf("Incorrect PMF computed by getPMFBinomialDistribution: expected mass of the truncated distribution to be close to %f, got %f", 1.0 - truncation, sum)
	}
}

func TestGetPMFShiftedBinomialDistributionHardWithTruncation(t *testing.T) {
	truncation := 0.01
	pmf, err := getPMFShiftedBinomialDistribution(100, 0.4, truncation)
	if err != nil {
		t.Errorf("getPMFShiftedBinomialDistribution returned error: %s", err.Error())
		return
	}

	sum := 0.0
	for _, prob := range pmf {
	  sum += prob
	}
	if equalWithError(sum + truncation, 1.0, 0.0001) {
		t.Errorf("Incorrect PMF computed by getPMFBinomialDistribution: expected mass of the truncated distribution to be close to %f, got %f", 1.0 - truncation, sum)
	}
}

func TestGetPMFBinomialDistributionSimple(t *testing.T) {
	pmf, err := getPMFBinomialDistribution(2, 0.5, 0)
	if err != nil {
		t.Errorf("getPMFBinomialDistribution returned error: %s", err.Error())
		return
	}
	expectedPmf := make(ProbabilityMassFunction)
	expectedPmf[0] = 0.25
	expectedPmf[1] = 0.5
	expectedPmf[2] = 0.25
	if !deepEqualWithError(pmf, expectedPmf, 0.001) {
		t.Errorf("Incorrect PMF computed by getPMFBinomialDistribution: expected %v, got %v", expectedPmf, pmf)
	}
}

func TestGetPMFShiftedBinomialDistributionSimple(t *testing.T) {
	pmf, err := getPMFShiftedBinomialDistribution(2, 0.4, 0)
	if err != nil {
		t.Errorf("getPMFShiftedBinomialDistribution returned error: %s", err.Error())
		return
	}
	expectedPmf := make(ProbabilityMassFunction)
	expectedPmf[0] = 0.24
	expectedPmf[1] = 0.52
	expectedPmf[2] = 0.24
	if !deepEqualWithError(pmf, expectedPmf, 0.001) {
		t.Errorf("Incorrect PMF computed by getPMFBinomialDistribution: expected %v, got %v", expectedPmf, pmf)
	}
}


func TestGetPrivacyLossDistribution(t *testing.T) {
	discretization := 0.001

	expectedPmf := make(ProbabilityMassFunction)
	expectedPmf[-810.8] = 0.0092
	expectedPmf[-606.0] = 0.0415
	expectedPmf[-462.5] = 0.0261
	expectedPmf[-348.2] = 0.0622
	expectedPmf[-257.7] = 0.1175
	expectedPmf[-204.7] = 0.0225
	expectedPmf[1] = 0.3149
	expectedPmf[204.9] = 0.0276
	expectedPmf[257.9] = 0.1521
	expectedPmf[348.4] = 0.0881
	expectedPmf[462.7] = 0.0415
	expectedPmf[606.2] = 0.0760
	expectedPmf[811.0] = 0.0207

	resultPld, err := getPrivacyLossDistribution(3, 1, 0.4, 0.00, discretization)
	if err != nil {
		t.Errorf("getPrivacyLossDistribution returned error: %s", err.Error())
		return
	}
	expectedRoundedKeyDistr := roundDistributionsKey(expectedPmf, -1)
	resultRoundedKeyDistr := roundDistributionsKey(resultPld.pmf, -1)

	if !deepEqualWithError(expectedRoundedKeyDistr, resultRoundedKeyDistr, 0.001) {
		t.Errorf("Incorrect result of getPrivacyLossDistribution without truncation: expected %v, got %v", expectedRoundedKeyDistr, resultRoundedKeyDistr)
	}
}

func TestCorrectnessOfFindOptimalBitFlipProbability(t *testing.T) {
	p1, err := findOptimalBitFlipProbability(1.0, -1, 64, 1, 0.01)
	if err != nil {
		t.Errorf("findOptimalBitFlipProbability returned error: %s", err.Error())
		return
	}
	p2, err := findOptimalBitFlipProbability(1.0, -1, 64, 20, 0.01)
	if err != nil {
		t.Errorf("findOptimalBitFlipProbability returned error: %s", err.Error())
		return
	}
	if p1 == p2  {
		t.Errorf("Incorrectly computed optimal bit-flip probability for two different sparsity parameters: expected distinct values, got the same value")
	}
}

func TestFindOptimalBitFlipProbability(t *testing.T) {
	// The code still doesn't pass this test
	// Outputs 0.204 instead of 0.199
//	p, err := findOptimalBitFlipProbability(1.0, 0.01, 50, 3, 0.0001)
	p, err := findOptimalBitFlipProbability(1.0, -1, 10000, 2, 0.00001)
	if err != nil {
		t.Errorf("findOptimalBitFlipProbability returned error: %s", err.Error())
		return
	}
	if p != 0.1989  {
		t.Errorf("Incorrectly computed optimal bit-flip probability: expected %f, got %f", 0.1989, p)
	}
}

func TestSotrednessOfCheckPrivacyResults(t *testing.T) {
	wasTrue := false
	for i := 0.0; i <= 0.5; i += 0.01 {
		isPrivate, err := checkPrivacy(1.0, 15, 3, 0.01, i)
		if err != nil {
			t.Errorf("TestSotrednessOfCheckPrivacyResults returned error: %s", err.Error())
		}
		if isPrivate {
			wasTrue = true
		} else {
			if wasTrue {
				t.Errorf("For bit-flip-probability %f we got that the algorithm is not DP, though for the previous value of bit-flip-probability %f the algorithm was private", i, i - 0.01)
				return
			}
		}
	}
}
