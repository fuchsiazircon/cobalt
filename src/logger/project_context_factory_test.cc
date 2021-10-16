// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/logger/project_context_factory.h"

#include <memory>

#include <gtest/gtest.h>

#include "src/logger/test_registries/project_context_factory_test_registry/a.cb.h"
#include "src/logger/test_registries/project_context_factory_test_registry/b.cb.h"
#include "src/logger/test_registries/project_context_factory_test_registry/c.cb.h"
#include "src/logging.h"
#include "src/public/lib/identifiers.h"
#include "third_party/abseil-cpp/absl/strings/escaping.h"

namespace cobalt::logger {

namespace {

// Returns the bytes of a serialized CobaltRegistry, corresponding to
// registry A, B or C, according as |which_registry| is equal to 1, 2, or 3.
std::string GetCobaltRegistryBytes(int which_registry) {
  std::string registry_text;
  switch (which_registry) {
    case 1:
      registry_text = std::string(a::kCobaltRegistryBase64);
      break;

    case 2:
      registry_text = std::string(b::kCobaltRegistryBase64);
      break;

    case 3:
      registry_text = std::string(c::kCobaltRegistryBase64);
      break;

    default:
      LOG(FATAL) << "Unexpected value for which_registry: " << which_registry;
  }
  std::string registry_bytes;
  EXPECT_TRUE(absl::Base64Unescape(registry_text, &registry_bytes));
  return registry_bytes;
}

}  // namespace

// Tests the methods of ProjectContext factory when it is constructed
// with invalid bytes.
TEST(ProjectContextFactoryTest, InvalidBytes) {
  ProjectContextFactory factory("Invalid bytes");
  EXPECT_FALSE(factory.is_valid());
  EXPECT_FALSE(factory.is_single_project());
<<<<<<< HEAD
  EXPECT_EQ(nullptr, factory.NewProjectContext(lib::CustomerIdentifier(11).WithProject(1)));
  EXPECT_EQ(nullptr, factory.NewProjectContext(lib::CustomerIdentifier(22).WithProject(1)));
=======
  EXPECT_EQ(nullptr, factory.NewProjectContext(CustomerId(11), ProjectId(1)));
  EXPECT_EQ(nullptr, factory.NewProjectContext(CustomerId(22), ProjectId(1)));
>>>>>>> 5120d247a7d ([NamedTypes] Switch registry types to named types)
  EXPECT_EQ(nullptr, factory.TakeSingleProjectContext());
}

// Tests the methods of ProjectContext factory when it is constructed
// with the bytes of registry A.
TEST(ProjectContextFactoryTest, RegistryA) {
  ProjectContextFactory factory(GetCobaltRegistryBytes(1));

  // Registry A is valid
  EXPECT_TRUE(factory.is_valid());

  // Registry A is a single Cobalt 1.0 poject.
  EXPECT_TRUE(factory.is_single_project());

  // Registry A contains Cobalt 1.0 project 11, but no project 22
<<<<<<< HEAD
  EXPECT_NE(nullptr, factory.NewProjectContext(lib::CustomerIdentifier(11).WithProject(1)).get());
  EXPECT_EQ(nullptr, factory.NewProjectContext(lib::CustomerIdentifier(22).WithProject(1)).get());
=======
  EXPECT_NE(nullptr, factory.NewProjectContext(CustomerId(11), ProjectId(1)).get());
  EXPECT_EQ(nullptr, factory.NewProjectContext(CustomerId(22), ProjectId(1)).get());
>>>>>>> 5120d247a7d ([NamedTypes] Switch registry types to named types)

  // Registry A does contain a single Cobalt 1.0 project.
  auto context = factory.TakeSingleProjectContext();
  EXPECT_NE(nullptr, context);

  // The single Cobalt 1.0 project contains metric 11 but not metric 22.
  EXPECT_NE(nullptr, context->GetMetric("Metric11"));
  EXPECT_EQ(nullptr, context->GetMetric("Metric22"));

  // The data has been removed from the factory.
<<<<<<< HEAD
  EXPECT_EQ(nullptr, factory.NewProjectContext(lib::CustomerIdentifier(11).WithProject(1)));
=======
  EXPECT_EQ(nullptr, factory.NewProjectContext(CustomerId(11), ProjectId(1)));
>>>>>>> 5120d247a7d ([NamedTypes] Switch registry types to named types)
  EXPECT_FALSE(factory.is_valid());
}

TEST(ProjectContextFactoryTest, RegistryB) {
  ProjectContextFactory factory(GetCobaltRegistryBytes(2));

  // Registry B is valid.
  EXPECT_TRUE(factory.is_valid());

  // Registry B is a single Cobalt 1.0 poject.
  EXPECT_TRUE(factory.is_single_project());

  // Registry B contains Cobalt 1.0 project 22, but no project 11
<<<<<<< HEAD
  EXPECT_EQ(nullptr, factory.NewProjectContext(lib::CustomerIdentifier(11).WithProject(1)).get());
  EXPECT_NE(nullptr, factory.NewProjectContext(lib::CustomerIdentifier(22).WithProject(1)).get());
=======
  EXPECT_EQ(nullptr, factory.NewProjectContext(CustomerId(11), ProjectId(1)).get());
  EXPECT_NE(nullptr, factory.NewProjectContext(CustomerId(22), ProjectId(1)).get());
>>>>>>> 5120d247a7d ([NamedTypes] Switch registry types to named types)

  // Registry B does contain a single Cobalt 1.0 project.
  auto context = factory.TakeSingleProjectContext();
  EXPECT_NE(nullptr, context);

  // The single Cobalt 1.0 project contains metric 22 but not metric 11.
  EXPECT_EQ(nullptr, context->GetMetric("Metric11"));
  EXPECT_NE(nullptr, context->GetMetric("Metric22"));

  // The data has been removed from the factory.
<<<<<<< HEAD
  EXPECT_EQ(nullptr, factory.NewProjectContext(lib::CustomerIdentifier(22).WithProject(1)));
=======
  EXPECT_EQ(nullptr, factory.NewProjectContext(CustomerId(22), ProjectId(1)));
>>>>>>> 5120d247a7d ([NamedTypes] Switch registry types to named types)
  EXPECT_FALSE(factory.is_valid());
}

TEST(ProjectContextFactoryTest, RegistryC) {
  ProjectContextFactory factory(GetCobaltRegistryBytes(3));

  // Registry C is valid.
  EXPECT_TRUE(factory.is_valid());

  // Registry C does not contain only a single project.
  EXPECT_FALSE(factory.is_single_project());

  // Registry C contains Cobalt 1.0 projects 11 and 22.
<<<<<<< HEAD
  auto context1 = factory.NewProjectContext(lib::CustomerIdentifier(11).WithProject(1));
  auto context2 = factory.NewProjectContext(lib::CustomerIdentifier(22).WithProject(1));
=======
  auto context1 = factory.NewProjectContext(CustomerId(11), ProjectId(1));
  auto context2 = factory.NewProjectContext(CustomerId(22), ProjectId(1));
>>>>>>> 5120d247a7d ([NamedTypes] Switch registry types to named types)
  EXPECT_NE(nullptr, context1.get());
  EXPECT_NE(nullptr, context2.get());

  EXPECT_NE(nullptr, context1->GetMetric("Metric11"));
  EXPECT_EQ(nullptr, context1->GetMetric("Metric22"));
  EXPECT_NE(nullptr, context2->GetMetric("Metric22"));
  EXPECT_EQ(nullptr, context2->GetMetric("Metric11"));
}

}  // namespace cobalt::logger
