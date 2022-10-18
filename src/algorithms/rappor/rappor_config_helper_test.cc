// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/algorithms/rappor/rappor_config_helper.h"

#include <gtest/gtest.h>

#include "src/registry/metric_definition.pb.h"
#include "src/registry/report_definition.pb.h"

namespace cobalt::rappor {

TEST(RapporConfigHelperTest, BasicRapporNumCategories) {
  MetricDefinition metric_definition;
  EXPECT_EQ(0u, RapporConfigHelper::BasicRapporNumCategories(metric_definition));

  metric_definition.add_metric_dimensions()->set_max_event_code(0);
  EXPECT_EQ(1u, RapporConfigHelper::BasicRapporNumCategories(metric_definition));

  // NOLINTNEXTLINE readability-magic-numbers
  metric_definition.mutable_metric_dimensions(0)->set_max_event_code(10);
  EXPECT_EQ(11u, RapporConfigHelper::BasicRapporNumCategories(metric_definition));

  // NOLINTNEXTLINE readability-magic-numbers
  metric_definition.add_metric_dimensions()->set_max_event_code(10);
  EXPECT_EQ(0u, RapporConfigHelper::BasicRapporNumCategories(metric_definition));
}

}  // namespace cobalt::rappor
