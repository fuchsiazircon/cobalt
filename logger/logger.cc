// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "logger/logger.h"

#include <memory>
#include <string>

#include "./logging.h"
#include "./observation2.pb.h"
#include "config/metric_definition.pb.h"
#include "config/report_definition.pb.h"
#include "encoder/observation_store.h"
#include "encoder/shipping_manager.h"
#include "event_store/event_store.h"
#include "logger/project_profile.h"
#include "util/encrypted_message_util.h"

namespace cobalt {

using encoder::ClientSecret;
using encoder::ObservationStore;
using encoder::ShippingManager;
using encoder::SystemDataInterface;
using event_store::EventStore;
using util::EncryptedMessageMaker;

namespace logger {

Logger::Logger(ClientSecret client_secret, EventStore* event_store,
               ObservationStore* observation_store,
               ShippingManager* shipping_manager,
               const EncryptedMessageMaker* observation_encrypter,
               const ProjectProfile* project,
               const SystemDataInterface* system_data)
    : client_secret_(std::move(client_secret)),
      event_store_(event_store),
      observation_store_(observation_store),
      shipping_manager_(shipping_manager),
      observation_encrypter_(observation_encrypter),
      project_(project),
      system_data_(system_data) {}

Status Logger::LogEvent(const std::string& metric_name,
                        uint32_t event_type_index) {
  auto* metric = project_->GetMetric(metric_name);
  if (metric == nullptr) {
    LOG(ERROR) << "There is no metric named " << metric_name << " registered "
               << "in project " << project_->DebugString();
    return kInvalidArguments;
  }
  if (metric->metric_type() != MetricDefinition::EVENT_OCCURRED) {
    LOG(ERROR) << "Metric " << metric_name << "in project "
               << project_->DebugString() << " is not of type EVENT_OCCURRED.";
    return kInvalidArguments;
  }
  if (event_type_index > metric->max_event_type_index()) {
    LOG(ERROR) << "The event_type_index " << event_type_index << " exceeds "
               << metric->max_event_type_index()
               << ", the max_event_type_index for Metric " << metric_name
               << " in project " << project_->DebugString();
    return kInvalidArguments;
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

    /////////////////// FROM encoder.cc ///////////////////
    // Compute the day_index.
    time_t current_time = current_time_;
    if (current_time <= 0) {
      // Use the real clock if we have not been given a static value for
      // current_time.
      current_time = std::time(nullptr);
    }
    uint32_t day_index =
        TimeToDayIndex(current_time, metric->time_zone_policy());
    if (day_index == UINT32_MAX) {
      // Invalid Metric: No time_zone_policy.
      LOG(ERROR) << "TimeZonePolicy unset for metric: (" << customer_id_ << ", "
                 << project_id_ << ", " << metric_id << ")";
      result.status = kInvalidConfig;
      return result;
    }

    // Create a new Observation and ObservationMetadata.
    result.observation.reset(new Observation());

    // Generate the random_id field. Currently we use 8 bytes but our
    // infrastructure allows us to change that in the future if we wish to. The
    // random_id is used by the Analyzer Service as part of a unique row key
    // for the observation in the Observation Store.
    static const size_t kNumRandomBytes = 8;
    result.observation->set_allocated_random_id(
        new std::string(kNumRandomBytes, 0));
    random_.RandomString(result.observation->mutable_random_id());

    result.metadata.reset(new ObservationMetadata());
    result.metadata->set_customer_id(customer_id_);
    result.metadata->set_project_id(project_id_);
    result.metadata->set_metric_id(metric_id);
    result.metadata->set_day_index(day_index);
    switch (metric->backend()) {
      case Metric::LEGACY_BACKEND:
        result.metadata->set_backend(ObservationMetadata::LEGACY_BACKEND);
        break;
      case Metric::V1_BACKEND:
        result.metadata->set_backend(ObservationMetadata::V1_BACKEND);
        break;
      default:
        LOG(ERROR) << "Metric config included a backend (" << metric->backend()
                   << ") that is not recognized.";
        result.status = kInvalidConfig;
        return result;
    }

    if (system_data_) {
      // If we were provided a SystemProfile, add the subset of fields specified
      // in system_profile_field.
      const auto& profile = system_data_->system_profile();
      for (const auto& field : metric->system_profile_field()) {
        switch (field) {
          case SystemProfileField::OS:
            result.metadata->mutable_system_profile()->set_os(profile.os());
            break;
          case SystemProfileField::ARCH:
            result.metadata->mutable_system_profile()->set_arch(profile.arch());
            break;
          case SystemProfileField::BOARD_NAME:
            result.metadata->mutable_system_profile()->set_board_name(
                profile.board_name());
            break;
          case SystemProfileField::PRODUCT_NAME:
            result.metadata->mutable_system_profile()->set_product_name(
                profile.product_name());
            break;
        }
      }
    }

    /////////////////// END: FROM encoder.cc ///////////////////

    Observation2 observation;
    auto encrypted_observation = std::make_unique<EncryptedMessage>();
    if (!observation_encrypter_->Encrypt(observation,
                                         encrypted_observation.get())) {
      LOG(ERROR) << "Encryption of an Observation failed.";
      return kOther;
    }
    std::unique_ptr<ObservationMetadata> observation_metadata;
    auto store_status = observation_store_->AddEncryptedObservation(
        std::move(encrypted_observation), std::move(observation_metadata));
    if (store_status != ObservationStore::kOk) {
      LOG(ERROR)
          << "ObservationStore::AddEncryptedObservation() failed with status "
          << store_status;
      return kOther;
    }
    shipping_manager_->NotifyObservationsAdded();
  }

  return kOK;
}

}  // namespace logger
}  // namespace cobalt
