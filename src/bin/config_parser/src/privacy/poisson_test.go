// Copyright 2023 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

package privacy

import (
	"math"
	"testing"

	"github.com/google/go-cmp/cmp"
)

func cmpFloat() cmp.Option {
	return cmp.Comparer(func(x, y float64) bool {
		return math.Abs(x-y) < 1e-10
	})
}

func TestPoissonDist(t *testing.T) {
	if d, err := newPoissonDist(-1.0); d != nil || err == nil {
		t.Error("Created a poisson distribution with negative parameter.")
	}

	lambda := 10.0
	dist, err := newPoissonDist(lambda)
	if err != nil {
		t.Fatalf("Could not create poisson distribution: %v", err)
	}

	length := 20
	goldCdf := make([]float64, length)
	goldPmf := make([]float64, length)
	gotCdf := make([]float64, length)
	gotPmf := make([]float64, length)

	for k := int(0); k < length; k++ {
		gotCdf[k] = dist.cdf(float64(k))
		gotPmf[k] = dist.pmf(float64(k))

		if k == 0 {
			goldPmf[0] = math.Exp(-lambda)
			goldCdf[0] = goldPmf[0]
		} else {
			goldPmf[k] = goldPmf[k-1] * lambda / float64(k)
			goldCdf[k] = goldCdf[k-1] + goldPmf[k]
		}

	}

	if s := cmp.Diff(goldPmf, gotPmf, cmpFloat()); len(s) > 0 {
		t.Errorf("goldPmf != gotPmf:\n%s", s)
	}

	if s := cmp.Diff(goldCdf, gotCdf, cmpFloat()); len(s) > 0 {
		t.Errorf("goldCdf != gotCdf:\n%s", s)
	}
}

func TestFindBoundary(t *testing.T) {
	expected := 5.0
	fn := func(x float64) bool { return x <= 5.5 }

	if got := findBoundary(fn); got != expected {
		t.Errorf("Expected findBoundary(fn) = %v but got %v.", expected, got)
	}
}

func TestPoissonParameterCalculatorIsPrivate(t *testing.T) {
	calc := PoissonParameterCalculator{
		discretization: 1e-5,
		truncation:     1e-15,
	}

	lambda := 85.9375
	sparsity := uint64(1)
	epsilon := 1.0
	delta := 1e-10

	if !calc.IsPrivate(lambda, sparsity, epsilon, delta) {
		t.Errorf("Expected lambda %v, to provide epsilon %v and delta %v privacy for sparsity %v.", lambda, epsilon, delta, sparsity)
	}

	lambda -= 10
	if calc.IsPrivate(lambda, sparsity, epsilon, delta) {
		t.Errorf("Expected lambda %v, not to provide epsilon %v and delta %v privacy for sparsity %v.", lambda, epsilon, delta, sparsity)
	}

	lambda = 1245.12
	sparsity = uint64(18)

	if !calc.IsPrivate(lambda, sparsity, epsilon, delta) {
		t.Errorf("Expected lambda %v, to provide epsilon %v and delta %v privacy for sparsity %v.", lambda, epsilon, delta, sparsity)
	}

	lambda -= 10
	if calc.IsPrivate(lambda, sparsity, epsilon, delta) {
		t.Errorf("Expected lambda %v, not to provide epsilon %v and delta %v privacy for sparsity %v.", lambda, epsilon, delta, sparsity)
	}
}
