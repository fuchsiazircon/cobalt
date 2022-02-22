#include "src/algorithms/random/distributions.h"

#include <random>

#include "src/algorithms/random/random.h"

namespace cobalt {

BernoulliDistribution::BernoulliDistribution(BitGeneratorInterface<uint32_t>* gen, Probability p)
    : gen_(gen) {
  dist_ = std::bernoulli_distribution(p.get());
}

bool BernoulliDistribution::Sample() { return dist_(*gen_); }

BinomialDistribution::BinomialDistribution(BitGeneratorInterface<uint32_t>* gen,
                                           uint64_t num_trials, Probability p)
    : gen_(gen) {
  dist_ = std::binomial_distribution<uint64_t>(num_trials, p.get());
}

uint64_t BinomialDistribution::Sample() { return dist_(*gen_); }

DiscreteUniformDistribution::DiscreteUniformDistribution(BitGeneratorInterface<uint32_t>* gen,
                                                         uint64_t min, uint64_t max)
    : gen_(gen) {
  dist_ = std::uniform_int_distribution<uint64_t>(min, max);
}

uint64_t DiscreteUniformDistribution::Sample() { return dist_(*gen_); }

GeometricDistribution::GeometricDistribution(BitGeneratorInterface<uint32_t>* gen, Probability p)
    : gen_(gen) {
  dist_ = std::geometric_distribution<uint64_t>(p.get());
}

uint64_t GeometricDistribution::Sample() { return dist_(*gen_); }

PoissonDistribution::PoissonDistribution(BitGeneratorInterface<uint32_t>* gen, PoissonParameter mean)
    : gen_(gen) {
  dist_ = std::poisson_distribution<>(mean.get());
}

int PoissonDistribution::Sample() { return dist_(*gen_); }

ZeroTruncatedPoissonDistribution::ZeroTruncatedPoissonDistribution(BitGeneratorInterface<uint32_t>* gen, PoissonParameter lambda)
  : gen_(gen), lambda_(lambda) {
    dist_ = std::uniform_real_distribution<>(0.0, 1.0);
  }

int ZeroTruncatedPoissonDistribution::Sample() {
  // We sample from the Zero-Truncated Poisson distribution using inverse-transform sampling.
  // First we generate a uniform real value between 0.0 and 1.0.
  double x = dist_(*gen_);
  double lambda = lambda_.get();

  // Then, we compute the CDF iteratively.
  int k = 1;
  double pdf_at_k = lambda * std::exp(-lambda) / (1 - std::exp(-lambda));
  double cdf_at_k = pdf_at_k;

  while (x > cdf_at_k) {
    k += 1;
    // For Zero-Truncated Poisson we have P(X=k) = P(X=k-1) * lambda / k;
    pdf_at_k = pdf_at_k * lambda / static_cast<double>(k);
    cdf_at_k += pdf_at_k;
  }

  return k;
}

}  // namespace cobalt
