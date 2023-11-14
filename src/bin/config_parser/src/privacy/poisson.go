package privacy

import (
	"math"

	"gonum.org/v1/gonum/mathext"
)

// Computes the probability of an output less than or equal to |x| for a poisson distribution with parameter |lambda|.
func poissonCdf(lambda float64, x float64) float64 {
	if x < 0 {
		return 0
	}

	return mathext.GammaIncRegComp(math.Floor(x+1), lambda)
}

// Computes the probability of an output of |x| for a poisson distribution with parameter |lambda|.
func poissonPmf(lambda, x float64) float64 {
	// Since the pmf for the Poisson distribution includes division by a factorial
	// it is hard to compute directly. This is why we compute the logarithm of the
	// pmf instead.
	lg, _ := math.Lgamma(x) // Computes log(x!)
	lpmf := x*math.Log(lambda) - lambda - lg
	return math.Exp(lpmf)
}

// Assuming fn is true for integers in the range [0, n] and false for all
// integers greater than n. This function will return n.
func findBoundary(fn func(x float64) bool) float64 {
	c1, c2 := 0.0, 1.0

	for {
		if !fn(c2) {
			break
		}

		c1 = c2
		c2 = c2 * 2
	}

	for c1 != c2 {
		mid := math.Ceil((c1 + c2) / 2)

		if fn(mid) {
			c1 = mid
		} else {
			c2 = mid - 1
		}
	}

	return c1
}

// Creates a privacy loss distribution relative to one observation being added.
func newPoissonAddPld(lambda, discretization, truncation float64) *PrivacyLossDistribution {
	lower := findBoundary(func(x float64) bool { return poissonCdf(lambda, x-1) <= truncation/2 })
	upper := 1 + findBoundary(func(x float64) bool { return (1 - poissonCdf(lambda, x)) > truncation/2 })

	pmf := make(ProbabilityMassFunction)

	// Upper truncated tail
	privacyLoss := math.Log(lambda / upper)
	roundedPrivacyLoss := int(math.Ceil(privacyLoss / discretization))
	pmf[roundedPrivacyLoss] = poissonCdf(lambda, upper)

	for x := lower; x <= upper; x++ {
		privacyLoss := math.Log(lambda / x)
		roundedPrivacyLoss := int(math.Ceil(privacyLoss / discretization))
		val, ok := pmf[roundedPrivacyLoss]
		if !ok {
			val = 0.0
		}
		pmf[roundedPrivacyLoss] = val + poissonPmf(lambda, x)

	}

	// Lower truncated tail
	infiniteMass := poissonCdf(lambda, lower-1)

	return &PrivacyLossDistribution{
		discretization:        discretization,
		infiniteMass:          infiniteMass,
		pmf:                   pmf,
		pessimisticEstimation: true,
	}
}

// Creates a privacy loss distribution relative to one observation being removed.
func newPoissonRemovePld(lambda, discretization, truncation float64) *PrivacyLossDistribution {
	lower := findBoundary(func(x float64) bool { return poissonCdf(lambda, x-2) <= truncation/2 })
	upper := 1 + findBoundary(func(x float64) bool { return (1 - poissonCdf(lambda, x-1)) > truncation/2 })

	pmf := make(ProbabilityMassFunction)

	// Lower truncated tail
	privacyLoss := math.Log(lower / lambda)
	roundedPrivacyLoss := int(math.Ceil(privacyLoss / discretization))
	pmf[roundedPrivacyLoss] = poissonCdf(lambda, lower-2)

	for x := lower; x <= upper; x++ {
		privacyLoss := math.Log(x / lambda)
		roundedPrivacyLoss := int(math.Ceil(privacyLoss / discretization))
		val, ok := pmf[roundedPrivacyLoss]
		if !ok {
			val = 0.0
		}
		pmf[roundedPrivacyLoss] = val + poissonPmf(lambda, x-1)
	}

	// Upper truncated tail
	infiniteMass := 1 - poissonCdf(lambda, upper-1)

	return &PrivacyLossDistribution{
		discretization:        discretization,
		infiniteMass:          infiniteMass,
		pmf:                   pmf,
		pessimisticEstimation: true,
	}
}

// Creates a privacy loss distribution using the specified parameter for the Poisson mechanism.
func newPoissonPld(lambda float64, sparsity uint64, discretization float64, truncation float64) (*PrivacyLossDistribution, error) {
	add := newPoissonAddPld(lambda, discretization, truncation)
	rm := newPoissonRemovePld(lambda, discretization, truncation)
	pld, err := composeHeterogeneousPLD(add, rm, truncation)

	if err != nil {
		return nil, err
	}

	return composeHomogeneousPLD(pld, sparsity, truncation)
}
