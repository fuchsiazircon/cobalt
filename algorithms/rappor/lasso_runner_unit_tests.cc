// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "algorithms/rappor/lasso_runner_test.h"

namespace cobalt {
namespace rappor {

// Tests of the correctness of the first step

TEST_F(LassoRunnerTest, ZeroSolution) {
// matrix with zero right hand side should get a zero solution no matter what penalty
}

TEST_F(LassoRunnerTest, FullLassoPath) {
// example where lasso path should be full
}

TEST_F(LassoRunnerTest, ShortLassoPath){
// example where lasso path should be short
}

TEST_F(LassoRunnerTest, StoppingCriteria) {
// run a bunch of examples and see if the stopping criteria are satisfied
}

TEST_F(LassoRunnerTest, SmallEpochsLimit) {
// change the epochs limit to a small one and see it is within bounds
}

}
}