// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "config/validation/rappor/valid_rappor_config.h"
#include "gtest/gtest.h"

namespace cobalt {
namespace config {
namespace validation {
namespace rappor {

TEST(ValidRapporConfigTest, TestMinPower2Above) {
  EXPECT_EQ(1u, ValidRapporConfig::MinPower2Above(0));
  EXPECT_EQ(1u, ValidRapporConfig::MinPower2Above(1));
  EXPECT_EQ(2u, ValidRapporConfig::MinPower2Above(2));
  EXPECT_EQ(4u, ValidRapporConfig::MinPower2Above(3));
  EXPECT_EQ(4u, ValidRapporConfig::MinPower2Above(4));
  EXPECT_EQ(8u, ValidRapporConfig::MinPower2Above(5));
  EXPECT_EQ(8u, ValidRapporConfig::MinPower2Above(6));
  EXPECT_EQ(8u, ValidRapporConfig::MinPower2Above(7));
  EXPECT_EQ(8u, ValidRapporConfig::MinPower2Above(8));
  EXPECT_EQ(16u, ValidRapporConfig::MinPower2Above(9));
  EXPECT_EQ(16u, ValidRapporConfig::MinPower2Above(10));
  EXPECT_EQ(16u, ValidRapporConfig::MinPower2Above(11));
  EXPECT_EQ(16u, ValidRapporConfig::MinPower2Above(12));
  EXPECT_EQ(16u, ValidRapporConfig::MinPower2Above(13));
  EXPECT_EQ(16u, ValidRapporConfig::MinPower2Above(14));
  EXPECT_EQ(16u, ValidRapporConfig::MinPower2Above(15));
  EXPECT_EQ(16u, ValidRapporConfig::MinPower2Above(16));
  EXPECT_EQ(32u, ValidRapporConfig::MinPower2Above(17));
}

TEST(ValidRapporConfigTest, TestConstructor) {
  RapporConfig config;
  config.set_prob_0_becomes_1(0.3);
  config.set_prob_1_stays_1(0.7);
  config.set_num_bloom_bits(64);
  config.set_num_hashes(5);

  config.set_num_cohorts(100);
  auto validator =
      ValidRapporConfig::GetValidRapporConfig(config).ConsumeValueOrDie();
  EXPECT_EQ(128u, validator->num_cohorts_2_power());

  config.set_num_cohorts(200);
  validator =
      ValidRapporConfig::GetValidRapporConfig(config).ConsumeValueOrDie();
  EXPECT_EQ(256u, validator->num_cohorts_2_power());

  config.set_num_cohorts(300);
  validator =
      ValidRapporConfig::GetValidRapporConfig(config).ConsumeValueOrDie();
  EXPECT_EQ(512u, validator->num_cohorts_2_power());

  config.set_num_cohorts(400);
  validator =
      ValidRapporConfig::GetValidRapporConfig(config).ConsumeValueOrDie();
  EXPECT_EQ(512u, validator->num_cohorts_2_power());

  config.set_num_cohorts(500);
  validator =
      ValidRapporConfig::GetValidRapporConfig(config).ConsumeValueOrDie();
  EXPECT_EQ(512u, validator->num_cohorts_2_power());

  config.set_num_cohorts(600);
  validator =
      ValidRapporConfig::GetValidRapporConfig(config).ConsumeValueOrDie();
  EXPECT_EQ(1024u, validator->num_cohorts_2_power());

  config.set_num_cohorts(1023);
  validator =
      ValidRapporConfig::GetValidRapporConfig(config).ConsumeValueOrDie();
  EXPECT_EQ(1024u, validator->num_cohorts_2_power());

  config.set_num_cohorts(1024);
  validator =
      ValidRapporConfig::GetValidRapporConfig(config).ConsumeValueOrDie();
  EXPECT_EQ(1024u, validator->num_cohorts_2_power());
}

}  // namespace rappor
}  // namespace validation
}  // namespace config
}  // namespace cobalt
