// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "logger/logger.h"

#include <memory>
#include <string>

#include "./logging.h"
#include "./observation2.pb.h"
#include "algorithms/rappor/rappor_encoder.h"
#include "config/encodings.pb.h"
#include "config/metric_definition.pb.h"
#include "config/report_definition.pb.h"
#include "encoder/observation_store.h"
#include "encoder/shipping_manager.h"
#include "event_store/event_store.h"
#include "logger/project_profile.h"
#include "util/clock.h"
#include "util/datetime_util.h"
#include "util/encrypted_message_util.h"

namespace cobalt {

using encoder::ClientSecret;
using encoder::ObservationStoreUpdateRecipient;
using encoder::ObservationStoreWriterInterface;
using encoder::SystemDataInterface;
using event_store::EventStore;
using rappor::BasicRapporEncoder;
using util::ClockInterface;
using util::EncryptedMessageMaker;
using util::SystemClock;
using util::TimeToDayIndex;

namespace logger {

Logger::Logger(ClientSecret client_secret, EventStore* event_store,
               ObservationStoreWriterInterface* observation_store,
               ObservationStoreUpdateRecipient* update_recipient,
               const EncryptedMessageMaker* observation_encrypter,
               const ProjectProfile* project,
               const SystemDataInterface* system_data)
    : client_secret_(std::move(client_secret)),
      event_store_(event_store),
      observation_store_(observation_store),
      update_recipient_(update_recipient),
      observation_encrypter_(observation_encrypter),
      project_(project),
      system_data_(system_data),
      clock_(new SystemClock()) {
  // event_store is allowed to be NULL for now.
  CHECK(observation_store);
  CHECK(update_recipient);
  CHECK(observation_encrypter);
  CHECK(project);
  // system_data is allowed to be NULL.
}

Status Logger::LogEvent(const std::string& metric_name,
                        uint32_t event_type_index) {
  auto* metric = project_->GetMetric(metric_name);
  if (metric == nullptr) {
    LOG(ERROR) << "There is no metric named '" << metric_name << "' registered "
               << "in project '" << project_->DebugString() << "'.";
    return kInvalidArguments;
  }
  if (metric->metric_type() != MetricDefinition::EVENT_OCCURRED) {
    LOG(ERROR) << "Metric '" << metric_name << "' in project '"
               << project_->DebugString() << "' is not of type EVENT_OCCURRED.";
    return kInvalidArguments;
  }
  if (event_type_index > metric->max_event_type_index()) {
    LOG(ERROR) << "The event_type_index " << event_type_index << " exceeds "
               << metric->max_event_type_index()
               << ", the max_event_type_index for Metric " << metric_name
               << " in project " << project_->DebugString() << ".";
    return kInvalidArguments;
  }

  // Compute the day_index.
  uint32_t day_index =
      TimeToDayIndex(std::chrono::system_clock::to_time_t(clock_->now()),
                     metric->time_zone_policy());
  if (day_index == UINT32_MAX) {
    // Invalid Metric: No time_zone_policy.
    LOG(ERROR) << "TimeZonePolicy unset for for Metric " << metric_name
               << " in project " << project_->DebugString();
    return kInvalidConfig;
  }

  // TODO(zmbush) Add the event to the Event Store here.

  for (const auto& report : metric->reports()) {
    if (report.report_type() != ReportDefinition::SIMPLE_OCCURRENCE_COUNT) {
      LOG(ERROR) << "Invalid Cobalt config: Report " << report.name()
                 << " for metric " << metric_name << " in project "
                 << project_->DebugString()
                 << " is not of type SIMPLE_OCCURRENCE_COUNT";
      return kInvalidConfig;
    }

    auto observation = std::make_unique<Observation2>();
    auto metadata = std::make_unique<ObservationMetadata>();

    // Generate the random_id field. Currently we use 8 bytes but our
    // infrastructure allows us to change that in the future if we wish to. The
    // random_id is used by the Analyzer Service as part of a unique row key
    // for the observation in the Observation Store.
    static const size_t kNumRandomBytes = 8;
    observation->set_allocated_random_id(new std::string(kNumRandomBytes, 0));
    random_.RandomString(observation->mutable_random_id());
    BasicRapporObservation* basic_rappor_observation =
        observation->mutable_basic_rappor();

    BasicRapporConfig basic_rappor_config;
    basic_rappor_config.set_prob_rr(0.0);
    basic_rappor_config.mutable_indexed_categories()->set_num_categories(
        metric->max_event_type_index() + 1);
    switch (report.local_privacy_noise_level()) {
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
        LOG(ERROR)
            << "Invalid Cobalt config: Report " << report.name()
            << " for metric " << metric_name << " in project "
            << project_->DebugString()
            << " does not have local_privacy_noise_level set to a legal value.";
        return kInvalidConfig;
    }

    BasicRapporEncoder basic_rappor_encoder(basic_rappor_config,
                                            client_secret_);
    ValuePart index_value;
    index_value.set_index_value(event_type_index);
    switch (
        basic_rappor_encoder.Encode(index_value, basic_rappor_observation)) {
      case rappor::kOK:
        break;

      case rappor::kInvalidConfig:
        LOG(ERROR) << "BasicRapporEncoder returned kInvalidConfig for: Report "
                   << report.name() << " for metric " << metric_name
                   << " in project " << project_->DebugString();
        return kOther;

      case rappor::kInvalidInput:
        LOG(ERROR) << "BasicRapporEncoder returned kInvalidInput for: Report "
                   << report.name() << " for metric " << metric_name
                   << " in project " << project_->DebugString();
        return kOther;
    }

    metadata->set_customer_id(project_->customer_id());
    metadata->set_project_id(project_->project_id());
    metadata->set_metric_id(metric->id());
    metadata->set_report_id(report.id());
    metadata->set_day_index(day_index);
    if (system_data_) {
      const auto& profile = system_data_->system_profile();
      if (report.system_profile_field_size() == 0) {
        metadata->mutable_system_profile()->set_board_name(
            profile.board_name());
        metadata->mutable_system_profile()->set_product_name(
            profile.product_name());
      } else {
        for (const auto& field : report.system_profile_field()) {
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

    auto encrypted_observation = std::make_unique<EncryptedMessage>();
    if (!observation_encrypter_->Encrypt(*observation,
                                         encrypted_observation.get())) {
      LOG(ERROR) << "Encryption of an Observation failed.";
      return kOther;
    }
    auto store_status = observation_store_->AddEncryptedObservation(
        std::move(encrypted_observation), std::move(metadata));
    if (store_status != ObservationStoreWriterInterface::kOk) {
      LOG(ERROR)
          << "ObservationStore::AddEncryptedObservation() failed with status "
          << store_status;
      return kOther;
    }

    update_recipient_->NotifyObservationsAdded();
  }

  return kOK;
}

}  // namespace logger
}  // namespace cobalt
