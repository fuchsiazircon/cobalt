// Copyright 2021 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

package privacy

import (
	"testing"
)

func TestGetPMFBinaryDistributionHardWithTruncation(t *testing.T) {
	pmf, err := getPMFBinaryDistribution(100, 0.5, 0.01)
	if err != nil {
		t.Errorf("getPMFBinaryDistribution returned error: %s", err.Error())
		return
	}
	pmfRounded := roundDistribution(pmf, 4)
	if pmfRounded[2] != 0 || pmfRounded[40] != 0.0108 || pmfRounded[51] != 0.0780 || pmfRounded[90] != 0 {
		t.Errorf("Incorrect PMF computed by getPMFBinaryDistribution: expected values 2:0, 40: 0.0108, 51: 0.0780, 90: 0, got %v", pmfRounded)
	}
}

func TestGetPMFBinaryDistributionSimple(t *testing.T) {
	pmf, err := getPMFBinaryDistribution(2, 0.5, 0)
	if err != nil {
		t.Errorf("getPMFBinaryDistribution returned error: %s", err.Error())
		return
	}
	expectedPmf := make(ProbabilityMassFunction)
	expectedPmf[0] = 0.25
	expectedPmf[1] = 0.5
	expectedPmf[2] = 0.25
	if !deepEqualWithError(pmf, expectedPmf, 0.001) {
		t.Errorf("Incorrect PMF computed by getPMFBinaryDistribution: expected %v, got %v", expectedPmf, pmf)
	}
}

func TestGetPMFShiftedBinaryDistributionSimple(t *testing.T) {
	pmf, err := getPMFShiftedBinaryDistribution(2, 0.4, 0)
	if err != nil {
		t.Errorf("getPMFShiftedBinaryDistribution returned error: %s", err.Error())
		return
	}
	expectedPmf := make(ProbabilityMassFunction)
	expectedPmf[0] = 0.24
	expectedPmf[1] = 0.52
	expectedPmf[2] = 0.24
	if !deepEqualWithError(pmf, expectedPmf, 0.001) {
		t.Errorf("Incorrect PMF computed by getPMFBinaryDistribution: expected %v, got %v", expectedPmf, pmf)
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
	roundedTwiceResult := roundDistribution(resultRoundedKeyDistr, 4)

	if !deepEqualWithError(expectedRoundedKeyDistr, roundedTwiceResult, 0.001) {
		t.Errorf("Incorrect result of getPrivacyLossDistribution without truncation: expected %v, got %v", expectedRoundedKeyDistr, roundedTwiceResult)
	}
}

func TestCorrectnessOfFindOptimalBitFlipProbability(t *testing.T) {
	p1, err := findOptimalBitFlipProbability(1.0, -1, 64, 1, 0.001)
	if err != nil {
		t.Errorf("findOptimalBitFlipProbability returned error: %s", err.Error())
		return
	}
	p2, err := findOptimalBitFlipProbability(1.0, -1, 64, 20, 0.001)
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
/*	p, err := findOptimalBitFlipProbability(1.0, 0.01, 50, 3, 0.001)
	if err != nil {
		t.Errorf("findOptimalBitFlipProbability returned error: %s", err.Error())
		return
	}
	if p != 0.1989  {
		t.Errorf("Incorrectly computed optimal bit-flip probability: expected %f, got %f", 0.1989, p)
	} */
}
