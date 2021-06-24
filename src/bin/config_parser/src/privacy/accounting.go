// Copyright 2021 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

package privacy

import (
	"math/cmplx"
	"math"
  "gonum.org/v1/gonum/dsp/fourier"
)

type lossDistributionValue map[float64]float64

// Finds maximal value of the key in a map. Probably can be changed to a call of a standard function
func maxKeyValue(distr lossDistributionValue) float64 {
	var max float64 = 0.0
	for key := range distr {
		if key > max {
			max = key
		}
	}
	return max
}

// Divide all probabilities in the distribution by the scale
// Required as forward FFT followed by reverse FFT return values multiplied by the size of the distribution (# elements in it)
func rescaleDistribution(distr lossDistributionValue, scale float64) lossDistributionValue {
	result := make(lossDistributionValue)
	for key, value := range distr {
		result[key] = value / scale
	}
	return result
}

// Discretize key-value pairs to integer keys
// TODO[optimization]: add shifting so the minimum non-zero element of the distribution is the first elemen if the array
// that will make the size of the resulting array smaller, hence will make the computation faster
func convertMapToFloat64Array(distr lossDistributionValue, size float64) []float64 {
	result := make([]float64, int(size))
	for key := range distr {
		result[int(key)] = distr[key]
	}
	return result
}

// Convolution of two discrete distributions ((mu1 * mu2)(g) = \sum_{h in G} mu1(h)mu2(g-h)), computed using FFT
// Convolution computation is required for PLD computations: first we construct two PLDs, then, by the properties that PLD of a product is a convolution of PLDs
// compute a final PLD as a convolution of two PLDs
func convolvePair(distr1, distr2 lossDistributionValue) lossDistributionValue {
	var finalArray []float64 = nil
	distrArray1 := convertMapToFloat64Array(distr1, maxKeyValue(distr1) + maxKeyValue(distr2) + 1)
	distrArray2 := convertMapToFloat64Array(distr2, maxKeyValue(distr1) + maxKeyValue(distr2) + 1)

	fft1 := fourier.NewFFT(len(distrArray1))
	fft2 := fourier.NewFFT(len(distrArray2))
	fft3 := fourier.NewFFT(len(distrArray1))
	coeff1 := fft1.Coefficients(nil, distrArray1)
	coeff2 := fft2.Coefficients(nil, distrArray2)

	for i := range coeff1 {
		coeff1[i] = coeff1[i] * coeff2[i]
	}

	reverseFft := fft3.Sequence(finalArray, coeff1)

	result := make(lossDistributionValue)
	for i, value := range reverseFft {
		result[float64(i)] = math.Round(value)
	}
	return result
}

// K-times repeated convolution of one discrete distributions with itself. Computed using FFT
// Used to compute a PLD of mu^k, as it is a k-degree convolution of PLD of mu
func convolveKTimes(distr lossDistributionValue, degree int64) lossDistributionValue {
	var finalArray []float64 = nil
	distrArray := convertMapToFloat64Array(distr, float64(degree) * maxKeyValue(distr) + 1)

	fft := fourier.NewFFT(len(distrArray))
	fft3 := fourier.NewFFT(len(distrArray))
	coeff := fft.Coefficients(nil, distrArray)

	for i := range coeff {
		coeff[i] = cmplx.Pow(coeff[i], complex(float64(degree), 0))
	}

	reverseFft := fft3.Sequence(finalArray, coeff)

	result := make(lossDistributionValue)
	for i, value := range reverseFft {
		result[float64(i)] = math.Round(value)
	}
	return result
	return make(lossDistributionValue)
}

// Generate privacy loss distribution (PLD) of two distributions
// PLD_{D1/D2}(y) = \sum_{o: y = ln{D1(o)/D2(o)} D1(o). In other words we compute the probability of the significant difference between
// the probabilities of the same outputs in the distributions.
// We refer to upperDistr to be distribution in the numerator, and lowerDistr is distribution in the denominator
func generatePrivacyLossDistribution(upperDistr, lowerDistr lossDistributionValue, massTruncationBound float64, discretizationInterval int64) (lossDistributionValue, float64) {
	// TODO add clarfications about rounding in pessimistic bounds
	var infMass float64 = 0.0
	// first, we have upper and lower distributions. If for output O probability of output of upper_distr is non-zero,
	// but it is zero for the lower distribution, then log(upper_dist(O)/lower_distr(O))=inf.
	// Hence we need to add mass of upper_dist(O) to the infinite mass
	pld := make(lossDistributionValue)
	for _, value := range upperDistr {
		if upperDistr[value] > 0 && lowerDistr[value] == 0 {
			infMass += upperDistr[value]
		}
	}

	// Here we compute the PLD
	// discretization is important here, so we will not have problems with keys
	for _, value := range lowerDistr {
		if upperDistr[value] > massTruncationBound {
			plsValue := upperDistr[value] / lowerDistr[value]
			pld[plsValue] += upperDistr[value]
			infMass += upperDistr[value]
		}
		// when we increase an infinity mass by probability of the truncated outcome
	}

	// As now we have floating numbers as keys, we have discretization problem, so we do some rounding
	roundedPld := make(lossDistributionValue)
	for _, value := range pld {
		// depending on the oprimistic or pessimistic estimate we round to floor or ceiling
		roundedValue := math.Floor(value / float64(discretizationInterval))
		roundedPld[roundedValue] += pld[value]
	}

	return roundedPld, infMass
}

// Compute PLS of a cross product of two distributions based on PLDs of each of the distributions
func computePrivacyLossDistributionOfSelfComposedPLD(distr lossDistributionValue, degree int64, infiniteMass float64) (lossDistributionValue, float64) {

	newInfiniteMass := 1 - math.Pow(1-infiniteMass, float64(degree))
	return convolveKTimes(distr, degree), newInfiniteMass
}

// Compute PLS of a cross product of two distributions based on PLDs of each of the distributions
func computePrivacyLossDistributionOfCrossProduct(distr1, distr2 lossDistributionValue, infiniteMass1, infiniteMass2 float64) (lossDistributionValue, float64) {
	// side note: probably it is better to add infinite mass to lossDistr type
	// we compute new infinite mass, based on a formula of a probability of two non-independent events
	newInfiniteMass := infiniteMass1 + infiniteMass2 - infiniteMass1*infiniteMass2
	return convolvePair(distr1, distr2), newInfiniteMass
}
