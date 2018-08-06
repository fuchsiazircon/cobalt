// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "logger/encoder.h"

#include <memory>
#include <string>

#include "./event.pb.h"
#include "./logging.h"
#include "./observation2.pb.h"
#include "algorithms/forculus/forculus_encrypter.h"
#include "algorithms/rappor/rappor_encoder.h"
#include "logger/logger.h"
#include "logger/project_context.h"

namespace cobalt {
namespace logger {

using ::cobalt::crypto::byte;
using ::cobalt::crypto::hash::DIGEST_SIZE;
using ::cobalt::encoder::ClientSecret;
using ::cobalt::encoder::SystemDataInterface;
using ::cobalt::forculus::ForculusEncrypter;
using ::cobalt::rappor::BasicRapporEncoder;
using ::cobalt::rappor::RapporEncoder;

namespace {
// Populates |*hash_out| with the SHA256 of |component|, unless |component|
// is empty in which case *hash_out is set to the empty string also. An
// empty string indicates that the component_name feature is not being used.
// We expect this to be a common case and in this case there is no point
// in using 32 bytes to represent the empty string. Returns true on success
// and false on failure (unexpected).
bool HashComponentNameIfNotEmpty(const std::string& component,
                                 std::string* hash_out) {
  CHECK(hash_out);
  if (component.empty()) {
    hash_out->resize(0);
    return true;
  }
  hash_out->resize(DIGEST_SIZE);
  return cobalt::crypto::hash::Hash((const byte*)component.data(),
                                    component.size(), (byte*)hash_out->data());
}
}  // namespace

Encoder::Context::Context(const MetricId metric, const ReportDefinition* report,
                          uint32_t day_index)
    : metric(metric), report(report), day_index(day_index) {}

Encoder::Encoder(ClientSecret client_secret,
                 const encoder::SystemDataInterface* system_data)
    : client_secret_(client_secret), system_data_(system_data) {}

Encoder::Result Encoder::EncodeBasicRapporObservation(
    const Context& context, uint32_t value_index,
    uint32_t num_categories) const {
  auto result = MakeObservation(context);
  auto* observation = result.observation.get();
  auto* basic_rappor_observation = observation->mutable_basic_rappor();

  BasicRapporConfig basic_rappor_config;
  basic_rappor_config.set_prob_rr(0.0);
  basic_rappor_config.mutable_indexed_categories()->set_num_categories(
      num_categories);
  switch (context.report->local_privacy_noise_level()) {
    case ReportDefinition::NONE:
      basic_rappor_config.set_prob_0_becomes_1(0.0);
      basic_rappor_config.set_prob_1_stays_1(1.0);
      break;

    case ReportDefinition::SMALL:
      basic_rappor_config.set_prob_0_becomes_1(0.01);
      basic_rappor_config.set_prob_1_stays_1(0.99);
      break;

    case ReportDefinition::MEDIUM:
      basic_rappor_config.set_prob_0_becomes_1(0.1);
      basic_rappor_config.set_prob_1_stays_1(0.9);
      break;

    case ReportDefinition::LARGE:
      basic_rappor_config.set_prob_0_becomes_1(0.25);
      basic_rappor_config.set_prob_1_stays_1(0.75);
      break;

    default:
      LOG(ERROR) << "Invalid Cobalt config: Report " << context.report->name()
                 << " for metric " << context.metric.metric_name()
                 << " in project " << context.metric.project().DebugString()
                 << " does not have local_privacy_noise_level set to a "
                    "recognized value.";
      result.status = kInvalidConfig;
      return result;
  }

  BasicRapporEncoder basic_rappor_encoder(basic_rappor_config, client_secret_);
  ValuePart index_value;
  index_value.set_index_value(value_index);
  switch (basic_rappor_encoder.Encode(index_value, basic_rappor_observation)) {
    case rappor::kOK:
      break;

    case rappor::kInvalidConfig:
      LOG(ERROR) << "BasicRapporEncoder returned kInvalidConfig for: Report "
                 << context.report->name() << " for metric "
                 << context.metric.metric_name() << " in project "
                 << context.metric.project().DebugString() << ".";
      result.status = kInvalidConfig;
      return result;

    case rappor::kInvalidInput:
      LOG(ERROR) << "BasicRapporEncoder returned kInvalidInput for: Report "
                 << context.report->name() << " for metric "
                 << context.metric.metric_name() << " in project "
                 << context.metric.project().DebugString() << ".";
      result.status = kInvalidArguments;
      return result;
  }
  return result;
}

Encoder::Result Encoder::EncodeRapporObservation(const Context& context,
                                                 const std::string& str) const {
  auto result = MakeObservation(context);
  auto* observation = result.observation.get();
  auto* rappor_observation = observation->mutable_string_rappor();

  RapporConfig rappor_config;
  rappor_config.set_num_hashes(2);

  // Compute heuristic for num_cohorts.
  // TODO(rudominer) Discuss this with mironov@.
  if (context.report->expected_population_size() == 0) {
    rappor_config.set_num_cohorts(50);
  } else if (context.report->expected_population_size() < 100) {
    rappor_config.set_num_cohorts(10);
  } else if (context.report->expected_population_size() < 10000) {
    rappor_config.set_num_cohorts(100);
  } else {
    rappor_config.set_num_cohorts(256);
  }

  // Compute heuristic for num_bloom_bits.
  // TODO(rudominer) Discuss this with mironov@.
  if (context.report->expected_string_set_size() == 0) {
    rappor_config.set_num_bloom_bits(128);
  } else if (context.report->expected_string_set_size() < 100) {
    rappor_config.set_num_bloom_bits(8);
  } else if (context.report->expected_string_set_size() < 1000) {
    rappor_config.set_num_bloom_bits(16);
  } else {
    rappor_config.set_num_bloom_bits(128);
  }

  rappor_config.set_prob_rr(0.0);
  switch (context.report->local_privacy_noise_level()) {
    case ReportDefinition::NONE:
      rappor_config.set_prob_0_becomes_1(0.0);
      rappor_config.set_prob_1_stays_1(1.0);
      break;

    case ReportDefinition::SMALL:
      rappor_config.set_prob_0_becomes_1(0.01);
      rappor_config.set_prob_1_stays_1(0.99);
      break;

    case ReportDefinition::MEDIUM:
      rappor_config.set_prob_0_becomes_1(0.1);
      rappor_config.set_prob_1_stays_1(0.9);
      break;

    case ReportDefinition::LARGE:
      rappor_config.set_prob_0_becomes_1(0.25);
      rappor_config.set_prob_1_stays_1(0.75);
      break;

    default:
      LOG(ERROR) << "Invalid Cobalt config: Report " << context.report->name()
                 << " for metric " << context.metric.metric_name()
                 << " in project " << context.metric.project().DebugString()
                 << " does not have local_privacy_noise_level set to a "
                    "recognized value.";
      result.status = kInvalidConfig;
      return result;
  }

  RapporEncoder rappor_encoder(rappor_config, client_secret_);
  ValuePart string_value;
  string_value.set_string_value(str);
  switch (rappor_encoder.Encode(string_value, rappor_observation)) {
    case rappor::kOK:
      break;

    case rappor::kInvalidConfig:
      LOG(ERROR) << "RapporEncoder returned kInvalidConfig for: Report "
                 << context.report->name() << " for metric "
                 << context.metric.metric_name() << " in project "
                 << context.metric.project().DebugString() << ".";
      result.status = kInvalidConfig;
      return result;

    case rappor::kInvalidInput:
      LOG(ERROR) << "RapporEncoder returned kInvalidInput for: Report "
                 << context.report->name() << " for metric "
                 << context.metric.metric_name() << " in project "
                 << context.metric.project().DebugString() << ".";
      result.status = kInvalidArguments;
      return result;
  }
  return result;
}

Encoder::Result Encoder::EncodeForculusObservation(
    const Context& context, const std::string& str) const {
  auto result = MakeObservation(context);
  auto* observation = result.observation.get();
  auto* forculus_observation = observation->mutable_forculus();
  ForculusConfig forculus_config;
  if (context.report->threshold() < 2) {
    LOG(ERROR) << "Invalid Cobalt config: Report " << context.report->name()
               << " for metric " << context.metric.metric_name()
               << " in project " << context.metric.project().DebugString()
               << " has an invalid value for |threshold|.";
    result.status = kInvalidConfig;
    return result;
  }
  forculus_config.set_threshold(context.report->threshold());
  forculus_config.set_epoch_type(DAY);
  ValuePart string_value;
  string_value.set_string_value(str);
  ForculusEncrypter forculus_encrypter(forculus_config,
                                       context.metric.project().customer_id(),
                                       context.metric.project().project_id(),
                                       context.metric.id(), "", client_secret_);

  switch (forculus_encrypter.EncryptValue(string_value, context.day_index,
                                          forculus_observation)) {
    case ForculusEncrypter::kOK:
      break;

    case ForculusEncrypter::kInvalidConfig:
      LOG(ERROR) << "ForculusEncrypter returned kInvalidConfig for: Report "
                 << context.report->name() << " for metric "
                 << context.metric.metric_name() << " in project "
                 << context.metric.project().DebugString() << ".";
      result.status = kInvalidConfig;
      return result;

    case ForculusEncrypter::kEncryptionFailed:
      LOG(ERROR) << "ForculusEncrypter returned kEncryptionFailed for: Report "
                 << context.report->name() << " for metric "
                 << context.metric.metric_name() << " in project "
                 << context.metric.project().DebugString() << ".";
      result.status = kOther;
  }
  return result;
}

Encoder::Result Encoder::EncodeIntegerEventObservation(
    const Context& context, uint32_t event_type_index,
    const std::string component, int64_t value) const {
  auto result = MakeObservation(context);
  auto* observation = result.observation.get();
  auto* integer_event_observation = observation->mutable_numeric_event();
  integer_event_observation->set_event_type_index(event_type_index);
  if (!HashComponentNameIfNotEmpty(
          component,
          integer_event_observation->mutable_component_name_hash())) {
    LOG(ERROR) << "Hashing the component name failed for: Report "
               << context.report->name() << " for metric "
               << context.metric.metric_name() << " in project "
               << context.metric.project().DebugString() << ".";
    result.status = kOther;
  };
  integer_event_observation->set_value(value);
  return result;
}

Encoder::Result Encoder::EncodeHistogramObservation(
    const Context& context, uint32_t event_type_index,
    const std::string component, HistogramPtr histogram) const {
  auto result = MakeObservation(context);
  auto* observation = result.observation.get();
  auto* histogram_observation = observation->mutable_histogram();
  histogram_observation->set_event_type_index(event_type_index);
  if (!HashComponentNameIfNotEmpty(
          component, histogram_observation->mutable_component_name_hash())) {
    LOG(ERROR) << "Hashing the component name failed for: Report "
               << context.report->name() << " for metric "
               << context.metric.metric_name() << " in project "
               << context.metric.project().DebugString() << ".";
    result.status = kOther;
  };
  histogram_observation->mutable_buckets()->Swap(histogram.get());
  return result;
}

Encoder::Result Encoder::MakeObservation(const Context& context) const {
  Result result;
  result.status = kOK;
  result.observation = std::make_unique<Observation2>();
  auto* observation = result.observation.get();
  result.metadata = std::make_unique<ObservationMetadata>();
  auto* metadata = result.metadata.get();

  // Generate the random_id field. Currently we use 8 bytes but our
  // infrastructure allows us to change that in the future if we wish to. The
  // random_id is used by the Analyzer Service as part of a unique row key
  // for the observation in the Observation Store.
  static const size_t kNumRandomBytes = 8;
  observation->set_allocated_random_id(new std::string(kNumRandomBytes, 0));
  random_.RandomString(observation->mutable_random_id());

  metadata->set_customer_id(context.metric.project().customer_id());
  metadata->set_project_id(context.metric.project().project_id());
  metadata->set_metric_id(context.metric.id());
  metadata->set_report_id(context.report->id());
  metadata->set_day_index(context.day_index);

  if (system_data_) {
    const auto& profile = system_data_->system_profile();
    if (context.report->system_profile_field_size() == 0) {
      metadata->mutable_system_profile()->set_board_name(profile.board_name());
      metadata->mutable_system_profile()->set_product_name(
          profile.product_name());
    } else {
      for (const auto& field : context.report->system_profile_field()) {
        switch (field) {
          case SystemProfileField::OS:
            metadata->mutable_system_profile()->set_os(profile.os());
            break;
          case SystemProfileField::ARCH:
            metadata->mutable_system_profile()->set_arch(profile.arch());
            break;
          case SystemProfileField::BOARD_NAME:
            metadata->mutable_system_profile()->set_board_name(
                profile.board_name());
            break;
          case SystemProfileField::PRODUCT_NAME:
            metadata->mutable_system_profile()->set_product_name(
                profile.product_name());
            break;
        }
      }
    }
  }

  return result;
}

}  // namespace logger
}  // namespace cobalt
