// Copyright 2021 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

package privacy

import (
	"testing"
	"reflect"
)

func TestConvolutionOfPair(t *testing.T) {
	distr1 := make(lossDistributionValue)
	distr1[0.0] = 1
	distr1[1.0] = 0
	distr2 := make(lossDistributionValue)
	distr2[0.0] = 0
	distr2[1.0] = 1
	result := convolvePair(distr1, distr2)
	if result[0.0] / 3.0 != 0.0 || result[1.0] / 3.0 != 1 || result[2.0] / 3.0 != -0.0 {
		t.Errorf("Incorrect result of convolution computation: expected [0:0 1:3 2:0], got %v", result)
	}
}

func TestConvolutionOfPair2(t *testing.T) {
	distr1 := make(lossDistributionValue)
	distr1[0.0] = 1
	distr1[1.0] = 0
	distr1[2.0] = 0
	distr2 := make(lossDistributionValue)
	distr2[0.0] = 0
	distr2[1.0] = 1
	distr2[2.0] = 1
	result := convolvePair(distr1, distr2)
	if result[0.0] / 5.0 != 0.0 || result[1.0] / 5.0 != 1 || result[2.0] / 5.0 != 1.0 || result[3.0] / 5.0 != 0.0 || result[4.0] / 5.0 != 0.0 {
		t.Errorf("Incorrect result of convolution computation: expected [0:0 1:5 2:5 3:0 4:0], got %v", result)
	}
}

func TestConvolution1Time(t *testing.T) {
	distr1 := make(lossDistributionValue)
	distr1[0.0] = 1
	distr1[1.0] = 0
	result := convolveKTimes(distr1, 1)
	if result[0.0] / 2.0 != 1.0 || result[1.0] / 2.0 != 0 {
		t.Errorf("Incorrect result of convolution computation: expected [0:0 1:3 2:0], got %v", result)
	}
}

func TestConvolution3Times(t *testing.T) {
	distr1 := make(lossDistributionValue)
	distr1[0.0] = 1
	distr1[1.0] = 0
	distr1[2.0] = 2
	resultPair := convolvePair(distr1, distr1)
	rescaledResultPair := rescaleDistribution(resultPair, 5)
	resultTriple := convolvePair(rescaledResultPair, distr1)
	resultConvolve3Times := convolveKTimes(distr1, 3)
	if !reflect.DeepEqual(resultTriple, resultConvolve3Times) {
		t.Errorf("Incorrect result of convolution computation: expected %v, got %v", resultTriple, resultConvolve3Times)
	}
}

func TestRescaleDistribution(t *testing.T) {
	distr1 := make(lossDistributionValue)
	distr1[0.0] = 3
	distr1[1.0] = 2
	result := rescaleDistribution(distr1, 2)
	if result[0.0] != 1.5 || result[1.0] != 1 {
		t.Errorf("Incorrect result of convolution computation: expected [0:1.5 1:1], got %v", result)
	}
}
