// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "logger/logger.h"

#include <memory>
#include <string>

#include "./event.pb.h"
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

namespace {

std::string EnumName(MetricDefinition::MetricType metric_type) {
  switch (metric_type) {
    case MetricDefinition::EVENT_OCCURRED:
      return "EVENT_OCCURRED";

    case MetricDefinition::EVENT_COUNT:
      return "EVENT_COUNT";

    default:
      return "UNKNOWN";
  }
}

std::string EnumName(ReportDefinition::ReportType report_type) {
  switch (report_type) {
    case ReportDefinition::SIMPLE_OCCURRENCE_COUNT:
      return "SIMPLE_OCCURRENCE_COUNT";

    case EVENT_COMPONENT_OCCURRENCE_COUNT:
      return "EVENT_COMPONENT_OCCURRENCE_COUNT";

    default:
      return "UNKNOWN";
  }
}

}  // namespace

Logger::EventRecord::EventRecord() : event(new Event()) {}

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
  EventRecord event_record;
  auto* occurrence_event = event_record.event->mutable_occurrence_event();
  occurrence_event->set_event_type_index(event_type_index);
  return Log(metric_name, MetricDefinition::EVENT_OCCURRED, &event_record);
}

Status Logger::LogEventCount(const std::string& metric_name,
                             uint32_t event_type_index,
                             const std::string& component,
                             int64_t period_duration_micros, uint32_t count) {
  EventRecord event_record;
  auto* count_event = event_record.event->mutable_count_event();
  count_event->set_event_type_index(event_type_index);
  count_event->set_component(component);
  count_event->set_period_duration_micros(period_duration_micros);
  count_event->set_count(count);
  return Log(metric_name, MetricDefinition::EVENT_COUNT, &event_record);
}

Status Logger::Log(const std::string metric_name,
                   MetricDefinition::MetricType expected_metric_type,
                   EventRecord* event_record) {
  auto status =
      InitializeEvent(metric_name, expected_metric_type, event_record);
  if (status != kOK) {
    return status;
  }

  // TODO(zmbush) Write |event| to the Event Store here.

  for (const auto& report : event_record->metric->reports()) {
    status = GenerateImmediateObservationIfRequired(report, *event_record);
    if (status != kOK) {
      return status;
    }
  }

  return kOK;
}

Status Logger::InitializeEvent(const std::string& metric_name,
                               MetricDefinition::MetricType expected_type,
                               EventRecord* event_record) {
  event_record->metric = project_->GetMetric(metric_name);
  if (event_record->metric == nullptr) {
    LOG(ERROR) << "There is no metric named '" << metric_name << "' registered "
               << "in project '" << project_->DebugString() << "'.";
    return kInvalidArguments;
  }
  if (event_record->metric->metric_type() != expected_type) {
    LOG(ERROR) << "Metric '" << metric_name << "' in project '"
               << project_->DebugString() << "' is not of type "
               << EnumName(expected_type);
    return kInvalidArguments;
  }

  // Compute the day_index.
  event_record->event->set_day_index(
      TimeToDayIndex(std::chrono::system_clock::to_time_t(clock_->now()),
                     event_record->metric->time_zone_policy()));

  return ValidateEvent(*event_record);
}

Status Logger::ValidateEvent(const EventRecord& event_record) {
  switch (event_record.metric->metric_type()) {
    // Each event type has its own validation logic.
    case MetricDefinition::EVENT_OCCURRED: {
      const auto& occurrence_event = event_record.event->occurrence_event();
      if (occurrence_event.event_type_index() >
          event_record.metric->max_event_type_index()) {
        LOG(ERROR) << "The event_type_index "
                   << occurrence_event.event_type_index() << " exceeds "
                   << event_record.metric->max_event_type_index()
                   << ", the max_event_type_index for Metric "
                   << event_record.metric->metric_name() << " in project "
                   << project_->DebugString() << ".";
        return kInvalidArguments;
      }
      break;
    }

    case MetricDefinition::EVENT_COUNT:
      break;

    default:
      break;
  }
  return kOK;
}

Status Logger::GenerateImmediateObservationIfRequired(
    const ReportDefinition& report, const EventRecord& event_record) {
  bool should_generate_immediate_observation = false;

  switch (event_record.metric->metric_type()) {
    // Each metric type has its own logic for generating immediate observations.
    case MetricDefinition::EVENT_OCCURRED: {
      switch (report.report_type()) {
        case ReportDefinition::SIMPLE_OCCURRENCE_COUNT:
          should_generate_immediate_observation = true;
          break;

        default:
          return BadReportType(*event_record.metric, report);
      }
      break;
    }

    case MetricDefinition::EVENT_COUNT: {
      switch (report.report_type()) {
        case ReportDefinition::EVENT_COMPONENT_OCCURRENCE_COUNT:
          should_generate_immediate_observation = true;
          break;

        default:
          return BadReportType(*event_record.metric, report);
      }
      break;
    }

    default:
      break;
  }
  if (should_generate_immediate_observation) {
    return GenerateImmediateObservation(report, event_record);
  }
  return kOK;
}

Status Logger::GenerateImmediateObservation(const ReportDefinition& report,
                                            const EventRecord& event_record) {
  auto observation = std::make_unique<Observation2>();
  auto metadata = std::make_unique<ObservationMetadata>();

  auto status = InitializeObservation(*event_record.metric, report,
                                      event_record.event->day_index(),
                                      observation.get(), metadata.get());
  if (status != kOK) {
    return status;
  }

  switch (report.report_type()) {
    // Each report type has its own immediate observation logic.
    case ReportDefinition::SIMPLE_OCCURRENCE_COUNT: {
      const auto& occurrence_event = event_record.event->occurrence_event();
      AddBasicRapporObservation(*event_record.metric, report,
                                occurrence_event.event_type_index(),
                                observation.get());
      break;
    }

    case ReportDefinition::EVENT_COMPONENT_OCCURRENCE_COUNT: {
      const auto& count_event = event_record.event->count_event();
      AddIntegerEventObservation(*event_record.metric, report, count_event,
                                 observation.get());
      break;
    }

    default:
      break;
  }

  return WriteObservation(*observation, std::move(metadata));
}

Status Logger::InitializeObservation(const MetricDefinition& metric,
                                     const ReportDefinition& report,
                                     uint32_t day_index,
                                     Observation2* observation,
                                     ObservationMetadata* metadata) {
  // Generate the random_id field. Currently we use 8 bytes but our
  // infrastructure allows us to change that in the future if we wish to. The
  // random_id is used by the Analyzer Service as part of a unique row key
  // for the observation in the Observation Store.
  static const size_t kNumRandomBytes = 8;
  observation->set_allocated_random_id(new std::string(kNumRandomBytes, 0));
  random_.RandomString(observation->mutable_random_id());

  metadata->set_customer_id(project_->customer_id());
  metadata->set_project_id(project_->project_id());
  metadata->set_metric_id(metric.id());
  metadata->set_report_id(report.id());
  metadata->set_day_index(day_index);
  if (system_data_) {
    const auto& profile = system_data_->system_profile();
    if (report.system_profile_field_size() == 0) {
      metadata->mutable_system_profile()->set_board_name(profile.board_name());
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
  return kOK;
}

Status Logger::AddBasicRapporObservation(const MetricDefinition& metric,
                                         const ReportDefinition& report,
                                         uint32_t event_type_index,
                                         Observation2* observation) {
  BasicRapporObservation* basic_rappor_observation =
      observation->mutable_basic_rappor();

  BasicRapporConfig basic_rappor_config;
  basic_rappor_config.set_prob_rr(0.0);
  basic_rappor_config.mutable_indexed_categories()->set_num_categories(
      metric.max_event_type_index() + 1);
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
          << "Invalid Cobalt config: Report " << report.name() << " for metric "
          << metric.metric_name() << " in project " << project_->DebugString()
          << " does not have local_privacy_noise_level set to a legal value.";
      return kInvalidConfig;
  }

  BasicRapporEncoder basic_rappor_encoder(basic_rappor_config, client_secret_);
  ValuePart index_value;
  index_value.set_index_value(event_type_index);
  switch (basic_rappor_encoder.Encode(index_value, basic_rappor_observation)) {
    case rappor::kOK:
      break;

    case rappor::kInvalidConfig:
      LOG(ERROR) << "BasicRapporEncoder returned kInvalidConfig for: Report "
                 << report.name() << " for metric " << metric.metric_name()
                 << " in project " << project_->DebugString();
      return kOther;

    case rappor::kInvalidInput:
      LOG(ERROR) << "BasicRapporEncoder returned kInvalidInput for: Report "
                 << report.name() << " for metric " << metric.metric_name()
                 << " in project " << project_->DebugString();
      return kOther;
  }
  return kOK;
}

Status Logger::AddIntegerEventObservation(const MetricDefinition& metric,
                                          const ReportDefinition& report,
                                          uint32_t event_type_index,
                                          const std::string component,
                                          int64_t value,
                                          Observation2* observation) {
  IntegerEventObservation* integer_event_observation =
      observation->mutable_numeric_event();
  integer_event_observation->set_event_index(event_type_index);
  std::string component_name_hash;
  // TODO(rudominer) Hash the component name here.
  component_name_hash = component;
  integer_event_observation->set_component_name_hash(component_name_hash);
  integer_event_observation->set_value(value);
}

Status Logger::WriteObservation(const Observation2& observation,
                                std::unique_ptr<ObservationMetadata> metadata) {
  auto encrypted_observation = std::make_unique<EncryptedMessage>();
  if (!observation_encrypter_->Encrypt(observation,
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
  return kOK;
}

Status Logger::BadReportType(const MetricDefinition& metric,
                             const ReportDefinition& report) {
  LOG(ERROR) << "Invalid Cobalt config: Report " << report.name()
             << " for metric " << metric.metric_name() << " in project "
             << project_->DebugString()
             << " is not of an appropriate type for the metric type.";
  return kInvalidConfig;
}

}  // namespace logger
}  // namespace cobalt
