// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_CONFIG_CLIENT_CONFIG_H_
#define COBALT_CONFIG_CLIENT_CONFIG_H_

#include <memory>
#include <string>
#include <utility>

#include "config/cobalt_registry.pb.h"
#include "config/encoding_config.h"
#include "config/encodings.pb.h"
#include "config/metric_config.h"
#include "config/metrics.pb.h"

namespace cobalt {
namespace config {

// ClientConfig provides a convenient interface to the Cobalt metrics
// registration system that is intended to be used by the Encoder client.
//
// Note that this class is part of Cobalt 0.1. An instance of a CobaltRegistry
// proto message may contain a mixture of Cobalt 1.0 and Cobalt 0.1 projects.
// A ClientConfig will ignore the Cobalt 1.0 projects and expose only the Cobalt
// 0.1 projects. See the class |ProjectConfigs| for the Cobalt 1.0 analogue of
// this class.
class ClientConfig {
 public:
  // Constructs and returns an instance of ClientConfig by first parsing
  // a CobaltRegistry proto message from |cobalt_registry_base64|, which should
  // contain the Base64 encoding of the bytes of the binary serialization of
  // such a message, and then extracting the Metrics and EncodingConfigs from
  // that.
  //
  // Note that the returned ClientConfig will only contain data for
  // the Cobalt 0.1 projects. Any Cobatl 1.0 projects contained in the
  // CobaltRegistry will be ignored.
  //
  // Returns nullptr to indicate failure.
  static std::unique_ptr<ClientConfig> CreateFromCobaltRegistryBase64(
      const std::string& cobalt_registry_base64);

  // Constructs and returns an instance of ClientConfig by first parsing
  // a CobaltRegistry proto message from |cobalt_registry_bytes|, which should
  // contain the bytes of the binary serialization of such a message, and then
  // extracting the Metrics and EncodingConfigs from that.
  //
  // Note that the returned ClientConfig will only contain data for
  // the Cobalt 0.1 projects. Any Cobatl 1.0 projects contained in the
  // CobaltRegistry will be ignored.
  //
  // Returns nullptr to indicate failure.
  static std::unique_ptr<ClientConfig> CreateFromCobaltRegistryBytes(
      const std::string& cobalt_registry_bytes);

  // DEPRECATED: This method is being removed. Do not use.
  //
  //
  // Constructs and returns an instance of ClientConfig by first parsing
  // a CobaltRegistry proto message with configuration only for a single project
  // from |cobalt_registry_bytes|. This should contain the bytes of the binary
  // serialization of such a message. Then extracts the Metrics and
  // EncodingConfigs from that. Also validates that the CobaltRegistry only
  // contains a single customer_id and project_id and returns the project_id
  // as the second value in the pair.
  static std::pair<std::unique_ptr<ClientConfig>, uint32_t>
  CreateFromCobaltProjectRegistryBytes(
      const std::string& cobalt_registry_bytes);

  // Constructs and returns an instance of ClientConfig by swapping all of
  // the Metrics and EncodingConfigs from the given |cobalt_registry|.
  //
  // Note that the returned ClientConfig will only contain data for
  // the Cobalt 0.1 projects. Any Cobatl 1.0 projects contained in the
  // CobaltRegistry will be ignored.
  //
  // Returns nullptr to indicate failure.
  static std::unique_ptr<ClientConfig> CreateFromCobaltRegistry(
      CobaltRegistry* cobalt_registry);

  // Returns the EncodingConfig with the given ID triple, or nullptr if there is
  // no such EncodingConfig. The caller does not take ownership of the returned
  // pointer.
  const EncodingConfig* EncodingConfig(uint32_t customer_id,
                                       uint32_t project_id,
                                       uint32_t encoding_config_id);

  // Returns the Metric with the given ID triple, or nullptr if there is
  // no such Metric. The caller does not take ownership of the returned
  // pointer.
  const class Metric* Metric(uint32_t customer_id, uint32_t project_id,
                             uint32_t metric_id);

  // Returns the Metric with the given triple, or nullptr if there is no
  // such Metric. The caller does not take ownership of the returned pointer.
  const class Metric* Metric(uint32_t customer_id, uint32_t project_id,
                             const std::string& metric_name);

  // Returns whether or not this instance of ClientConfig contains data for
  // exactly one Cobalt 0.1 project.
  bool is_single_project() { return is_single_project_; }

  // Returns whether or not this instance of ClientConfig contains no
  // project data.
  bool is_empty() { return is_empty_; }

  // If is_single_project() is true then this returns the customer ID of
  // the single project. Otherwise the return value is undefined.
  uint32_t single_customer_id() { return single_customer_id_; }

  // If is_single_project() is true then this returns the project ID of
  // the single project. Otherwise the return value is undefined.
  uint32_t single_project_id() { return single_project_id_; }

  // DEPRECATED: This method is being removed. Do not use.
  bool IsLegacy() { return !single_customer_config_; }

  // DEPRECATED: This method is being removed. Do not use.
  // If is_single_project() is true and IsLegacy() is false then this
  // method returns the single CustomerConfig form the CobaltRegistry.
  std::unique_ptr<CustomerConfig> TakeCustomerConfig() {
    return std::move(single_customer_config_);
  }

 private:
  // Constructs an ClientConfig that wraps the given registries. (v0.1)
  ClientConfig(std::shared_ptr<config::EncodingRegistry> encoding_configs,
               std::shared_ptr<config::MetricRegistry> metrics);

  std::shared_ptr<config::EncodingRegistry> encoding_configs_;
  std::shared_ptr<config::MetricRegistry> metrics_;

  // DEPRECATED: This field is being removed. Do not use.
  // If there is only a single project and it is of type Cobalt 1.0
  // then this holds the single CustomerConfig.
  std::unique_ptr<CustomerConfig> single_customer_config_;

  bool is_single_project_;
  bool is_empty_ = true;
  uint32_t single_customer_id_ = 0;
  uint32_t single_project_id_ = 0;
};

}  // namespace config
}  // namespace cobalt

#endif  // COBALT_CONFIG_CLIENT_CONFIG_H_
