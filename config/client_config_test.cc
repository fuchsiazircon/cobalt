// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "config/client_config.h"

#include <memory>
#include <string>
#include <utility>

#include "./logging.h"
#include "config/cobalt_registry.pb.h"
#include "config/encoding_config.h"
#include "config/encodings.pb.h"
#include "config/metric_config.h"
#include "config/metrics.pb.h"
#include "third_party/googletest/googletest/include/gtest/gtest.h"
#include "util/crypto_util/base64.h"

namespace cobalt::config {

namespace {
void AddMetric(int customer_id, int project_id, int id,
               CobaltRegistry* cobalt_registry) {
  Metric* metric = cobalt_registry->add_metric_configs();
  metric->set_customer_id(customer_id);
  metric->set_project_id(project_id);
  metric->set_id(id);
}

void AddMetric(int id, CobaltRegistry* cobalt_registry) {
  AddMetric(id, id, id, cobalt_registry);
}

void AddEncodingConfig(int customer_id, int project_id, int id,
                       CobaltRegistry* cobalt_registry) {
  EncodingConfig* encoding_config = cobalt_registry->add_encoding_configs();
  encoding_config->set_customer_id(customer_id);
  encoding_config->set_project_id(project_id);
  encoding_config->set_id(id);
}

void AddEncodingConfig(int id, CobaltRegistry* cobalt_registry) {
  AddEncodingConfig(id, id, id, cobalt_registry);
}

std::unique_ptr<ClientConfig> CreateFromCopyOfRegistry(
    const CobaltRegistry& registry) {
  std::string cobalt_registry_bytes;
  EXPECT_TRUE(registry.SerializeToString(&cobalt_registry_bytes));
  return ClientConfig::CreateFromCobaltRegistryBytes(cobalt_registry_bytes);
}

}  // namespace

TEST(ClientConfigTest, CreateFromCobaltRegistryBytes) {
  std::string cobalt_registry_bytes;
  CobaltRegistry cobalt_registry;
  const auto nonexistent_id = 41;
  const auto an_id = 42;
  const auto another_id = 43;
  AddMetric(an_id, &cobalt_registry);
  AddMetric(another_id, &cobalt_registry);
  AddEncodingConfig(an_id, &cobalt_registry);
  AddEncodingConfig(another_id, &cobalt_registry);
  ASSERT_TRUE(cobalt_registry.SerializeToString(&cobalt_registry_bytes));
  auto client_config =
      ClientConfig::CreateFromCobaltRegistryBytes(cobalt_registry_bytes);
  ASSERT_NE(nullptr, client_config);
  EXPECT_EQ(nullptr, client_config->EncodingConfig(
                         nonexistent_id, nonexistent_id, nonexistent_id));
  EXPECT_NE(nullptr, client_config->EncodingConfig(an_id, an_id, an_id));
  EXPECT_NE(nullptr,
            client_config->EncodingConfig(another_id, another_id, another_id));
  EXPECT_EQ(nullptr, client_config->Metric(nonexistent_id, nonexistent_id,
                                           nonexistent_id));
  EXPECT_NE(nullptr, client_config->Metric(an_id, an_id, an_id));
  EXPECT_NE(nullptr, client_config->Metric(another_id, another_id, another_id));
}

TEST(ClientConfigTest, CreateFromCobaltRegistryBase64) {
  std::string cobalt_registry_bytes;
  CobaltRegistry cobalt_registry;
  const auto nonexistent_id = 41;
  const auto an_id = 42;
  const auto another_id = 43;
  AddMetric(an_id, &cobalt_registry);
  AddMetric(another_id, &cobalt_registry);
  AddEncodingConfig(an_id, &cobalt_registry);
  AddEncodingConfig(another_id, &cobalt_registry);
  ASSERT_TRUE(cobalt_registry.SerializeToString(&cobalt_registry_bytes));
  std::string cobalt_registry_base64;
  crypto::Base64Encode(cobalt_registry_bytes, &cobalt_registry_base64);
  auto client_config =
      ClientConfig::CreateFromCobaltRegistryBase64(cobalt_registry_base64);
  ASSERT_NE(nullptr, client_config);
  EXPECT_EQ(nullptr, client_config->EncodingConfig(
                         nonexistent_id, nonexistent_id, nonexistent_id));
  EXPECT_NE(nullptr, client_config->EncodingConfig(an_id, an_id, an_id));
  EXPECT_NE(nullptr,
            client_config->EncodingConfig(another_id, another_id, another_id));
  EXPECT_EQ(nullptr, client_config->Metric(nonexistent_id, nonexistent_id,
                                           nonexistent_id));
  EXPECT_NE(nullptr, client_config->Metric(an_id, an_id, an_id));
  EXPECT_NE(nullptr, client_config->Metric(another_id, another_id, another_id));
}

// Tests the method CreateFromCobaltRegistry along with the accessors
// is_single_project(), is_empty(), single_customer_id() and single_project_id()
// and IsLegacy(), in the case that the CobaltRegistry contains only Cobalt 0.1
// data and no Cobalt 1.0 data.
TEST(ClientConfigTest, CreateFromCobaltRegistry) {
  CobaltRegistry cobalt_registry;
  auto client_config = CreateFromCopyOfRegistry(cobalt_registry);
  const uint32_t a_metric_id = 42;
  const uint32_t another_metric_id = 43;

  EXPECT_TRUE(client_config->is_empty());
  EXPECT_FALSE(client_config->is_single_project());

  // Check that even though we have not added any metrics, querying for
  // a metric does not cause a crash.
  EXPECT_EQ(nullptr, client_config->Metric(1, 1, 1));

  AddMetric(a_metric_id, &cobalt_registry);
  client_config = CreateFromCopyOfRegistry(cobalt_registry);
  EXPECT_FALSE(client_config->is_empty());
  EXPECT_TRUE(client_config->is_single_project());
  EXPECT_EQ(a_metric_id, client_config->single_customer_id());
  EXPECT_EQ(a_metric_id, client_config->single_project_id());

  AddEncodingConfig(a_metric_id, &cobalt_registry);
  client_config = CreateFromCopyOfRegistry(cobalt_registry);
  EXPECT_FALSE(client_config->is_empty());
  EXPECT_TRUE(client_config->is_single_project());
  EXPECT_EQ(a_metric_id, client_config->single_customer_id());
  EXPECT_EQ(a_metric_id, client_config->single_project_id());

  AddMetric(another_metric_id, &cobalt_registry);
  client_config = CreateFromCopyOfRegistry(cobalt_registry);
  EXPECT_FALSE(client_config->is_empty());
  EXPECT_FALSE(client_config->is_single_project());
}

}  // namespace cobalt::config
