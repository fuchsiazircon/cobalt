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

func roundDistribution(distr lossDistributionValue, precision float64) lossDistributionValue {
	multiplier := math.Pow(10, precision)
	result := make(lossDistributionValue)
	for key, value := range distr {
		result[key] = math.Round(value*multiplier) / multiplier
	}
	return result
}

// Finds maximal value of the key in a map. Probably can be changed to a standard go-library call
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

// TODO: use truncatedMass to cut values with small mass
// Convolution of two discrete distributions ((mu1 * mu2)(g) = \sum_{h in G} mu1(h)mu2(g-h)), computed using FFT
// Convolution computation is required for PLD computations: first we construct two PLDs, then, by the properties that PLD of a product is a convolution of PLDs
// compute a final PLD as a convolution of two PLDs
func convolvePair(distr1, distr2 lossDistributionValue, truncatedMass float64) lossDistributionValue {
	var finalArray []float64 = nil
	distrArray1 := convertMapToFloat64Array(distr1, maxKeyValue(distr1)+maxKeyValue(distr2)+1)
	distrArray2 := convertMapToFloat64Array(distr2, maxKeyValue(distr1)+maxKeyValue(distr2)+1)

	fft1 := fourier.NewFFT(len(distrArray1))
	fft2 := fourier.NewFFT(len(distrArray2))
	fft3 := fourier.NewFFT(len(distrArray1))
	coeff1 := fft1.Coefficients(nil, distrArray1)
	coeff2 := fft2.Coefficients(nil, distrArray2)

	for i := range coeff1 {
		coeff1[i] = coeff1[i] * coeff2[i]
	}

	reverseFft := fft3.Sequence(finalArray, coeff1)

	//TODO care about truncatedMass here and discretization parameters
	result := make(lossDistributionValue)
	for i, value := range reverseFft {
		result[float64(i)] = value
	}
	return result
}

// TODO: add truncated mass computations
// K-times repeated convolution of one discrete distributions with itself. Computed using FFT
// Used to compute a PLD of mu^k, as it is a k-degree convolution of PLD of mu
func convolveKTimes(distr lossDistributionValue, degree int64, truncatedMass float64) lossDistributionValue {
	var finalArray []float64 = nil
	distrArray := convertMapToFloat64Array(distr, float64(degree)*maxKeyValue(distr)+1)

	fft := fourier.NewFFT(len(distrArray))
	fft3 := fourier.NewFFT(len(distrArray))
	coeff := fft.Coefficients(nil, distrArray)

	for i := range coeff {
		coeff[i] = cmplx.Pow(coeff[i], complex(float64(degree), 0))
	}

	reverseFft := fft3.Sequence(finalArray, coeff)

	result := make(lossDistributionValue)
	for i, value := range reverseFft {
		result[float64(i)] = value
	}
	return result
	return make(lossDistributionValue)
}

//TODO: add tests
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
func computePLDSelfComposition(distr lossDistributionValue, degree int64, truncatedMass, infiniteMass float64, pessimistic bool) (lossDistributionValue, float64) {
	newInfiniteMass := 1 - math.Pow(1-infiniteMass, float64(degree))
	// Currently truncation supported only for pessimistic bound computation
	if pessimistic {
		return convolveKTimes(distr, degree, truncatedMass), newInfiniteMass + truncatedMass
	}
	// Need to return error for case of pessimistic bound
	return convolveKTimes(distr, degree, 0.0), newInfiniteMass
}

// TODO add class of PLD to store discretization and estimation types
// Compute PLS of a cross product of two distributions based on PLDs of each of the distributions
func computePLDComposition(distr1, distr2 lossDistributionValue, truncatedMass, infiniteMass1, infiniteMass2 float64, pessimistic bool) (lossDistributionValue, float64) {
	// side note: probably it is better to add infinite mass to lossDistr type
	// we compute new infinite mass, based on a formula of a probability of two non-independent events
	newInfiniteMass := infiniteMass1 + infiniteMass2 - infiniteMass1*infiniteMass2
	if pessimistic {
		newInfiniteMass += truncatedMass
	}
	return convolvePair(distr1, distr2, truncatedMass), newInfiniteMass
}
