package privacy

import "testing"
import "fmt"

func TestFindLargestX(t *testing.T) {
	expected := 5.0
	fn := func(x float64) bool { return x <= 5.5 }

	if got := findBoundary(fn); got != expected {
		t.Errorf("Expected findBoundary(fn) = %v but got %v.", expected, got)
	}
}

func TestPoissonPld(t *testing.T) {
	lambda := 85.9375
	sparsity := uint64(1)
	epsilon := 1.0
	delta := 1e-10
	discretization := 10e-4
	truncation := 10e-15

	fmt.Printf("starting\n")
	pld, err := newPoissonPld(lambda, sparsity, discretization, truncation)
	if err != nil {
		t.Fatalf("Could not construct poisson pld: %v", err)
	}

	if got := pld.getDeltaForPrivacyLossDistribution(epsilon); got > delta {
		t.Errorf("Expected at most %v, got %v", delta, got)
	}
	fmt.Printf("done!\n")
}
