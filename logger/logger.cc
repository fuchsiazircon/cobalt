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
#include "logger/project_context.h"
#include "util/clock.h"
#include "util/datetime_util.h"
#include "util/encrypted_message_util.h"

namespace cobalt {
namespace logger {

using ::cobalt::encoder::ObservationStoreUpdateRecipient;
using ::cobalt::encoder::ObservationStoreWriterInterface;
using ::cobalt::util::EncryptedMessageMaker;
using ::cobalt::util::SystemClock;
using ::cobalt::util::TimeToDayIndex;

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

    case ReportDefinition::EVENT_COMPONENT_OCCURRENCE_COUNT:
      return "EVENT_COMPONENT_OCCURRENCE_COUNT";

    default:
      return "UNKNOWN";
  }
}

}  // namespace

Logger::EventRecord::EventRecord() : event(new Event()) {}

Logger::Logger(const Encoder* encoder,
               ObservationStoreWriterInterface* observation_store,
               ObservationStoreUpdateRecipient* update_recipient,
               const EncryptedMessageMaker* observation_encrypter,
               const ProjectContext* project)
    : encoder_(encoder),
      observation_store_(observation_store),
      update_recipient_(update_recipient),
      observation_encrypter_(observation_encrypter),
      project_(project),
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

Status Logger::LogElapsedTime(const std::string& metric_name,
                              uint32_t event_type_index,
                              const std::string& component,
                              int64_t elapsed_micros) {
  EventRecord event_record;
  auto* elapsed_time_event = event_record.event->mutable_elapsed_time_event();
  elapsed_time_event->set_event_type_index(event_type_index);
  elapsed_time_event->set_component(component);
  elapsed_time_event->set_elapsed_micros(elapsed_micros);
  return Log(metric_name, MetricDefinition::ELAPSED_TIME, &event_record);
}

Status Logger::LogFrameRate(const std::string& metric_name,
                            uint32_t event_type_index,
                            const std::string& component, float fps) {
  EventRecord event_record;
  auto* frame_rate_event = event_record.event->mutable_frame_rate_event();
  frame_rate_event->set_event_type_index(event_type_index);
  frame_rate_event->set_component(component);
  frame_rate_event->set_frames_per_1000_seconds(std::round(fps * 1000.0));
  return Log(metric_name, MetricDefinition::FRAME_RATE, &event_record);
}

Status Logger::LogMemoryUsage(const std::string& metric_name,
                              uint32_t event_type_index,
                              const std::string& component, int64_t bytes) {
  EventRecord event_record;
  auto* memory_usage_event = event_record.event->mutable_memory_usage_event();
  memory_usage_event->set_event_type_index(event_type_index);
  memory_usage_event->set_component(component);
  memory_usage_event->set_bytes(bytes);
  return Log(metric_name, MetricDefinition::MEMORY_USAGE, &event_record);
}

Status Logger::Log(const std::string metric_name,
                   MetricDefinition::MetricType expected_metric_type,
                   EventRecord* event_record) {
  auto status =
      InitializeEvent(metric_name, expected_metric_type, event_record);
  if (status != kOK) {
    return status;
  }

  for (const auto& report : event_record->metric->reports()) {
    status = MaybeGenerateImmediateObservation(report, *event_record);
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

    default:
      break;
  }
  return kOK;
}

Status Logger::MaybeGenerateImmediateObservation(
    const ReportDefinition& report, const EventRecord& event_record) {
  const MetricDefinition& metric = *event_record.metric;
  const Event& event = *event_record.event;
  Encoder::Result encoder_result;
  encoder_result.status = kOK;

  switch (metric.metric_type()) {
    // Each metric type has its own logic for generating immediate observations.
    case MetricDefinition::EVENT_OCCURRED: {
      CHECK(event.has_occurrence_event());
      const auto& occurrence_event = event.occurrence_event();
      switch (report.report_type()) {
        // Each report type has its own logic for generating immediate
        // observations.
        case ReportDefinition::SIMPLE_OCCURRENCE_COUNT: {
          encoder_result = encoder_->EncodeBasicRapporObservation(
              metric, report, event.day_index(),
              occurrence_event.event_type_index());
          break;
        }

        default:
          return BadReportType(metric, report);
      }
      break;
    }

    case MetricDefinition::EVENT_COUNT: {
      CHECK(event.has_count_event());
      const auto& count_event = event.count_event();
      switch (report.report_type()) {
        // Each report type has its own logic for generating immediate
        // observations.
        case ReportDefinition::EVENT_COMPONENT_OCCURRENCE_COUNT: {
          encoder_result = encoder_->EncodeIntegerEventObservation(
              metric, report, event.day_index(), count_event.event_type_index(),
              count_event.component(), count_event.count());
          break;
        }

        default:
          return BadReportType(*event_record.metric, report);
      }
      break;
    }

    case MetricDefinition::ELAPSED_TIME: {
      CHECK(event.has_elapsed_time_event());
      const auto& elapsed_time_event = event.elapsed_time_event();
      switch (report.report_type()) {
        // Each report type has its own logic for generating immediate
        // observations.
        case ReportDefinition::NUMERIC_AGGREGATION:
        case ReportDefinition::NUMERIC_PERF_RAW_DUMP:
        case ReportDefinition::INT_RANGE_HISTOGRAM: {
          encoder_result = encoder_->EncodeIntegerEventObservation(
              metric, report, event.day_index(),
              elapsed_time_event.event_type_index(),
              elapsed_time_event.component(),
              elapsed_time_event.elapsed_micros());
          break;
        }

        default:
          return BadReportType(*event_record.metric, report);
      }
      break;
    }

    case MetricDefinition::FRAME_RATE: {
      CHECK(event.has_frame_rate_event());
      const auto& frame_rate_event = event.frame_rate_event();
      switch (report.report_type()) {
        // Each report type has its own logic for generating immediate
        // observations.
        case ReportDefinition::NUMERIC_AGGREGATION:
        case ReportDefinition::NUMERIC_PERF_RAW_DUMP:
        case ReportDefinition::INT_RANGE_HISTOGRAM: {
          encoder_result = encoder_->EncodeIntegerEventObservation(
              metric, report, event.day_index(),
              frame_rate_event.event_type_index(), frame_rate_event.component(),
              frame_rate_event.frames_per_1000_seconds());
          break;
        }

        default:
          return BadReportType(*event_record.metric, report);
      }
      break;
    }

    case MetricDefinition::MEMORY_USAGE: {
      CHECK(event.has_memory_usage_event());
      const auto& memory_usage_event = event.memory_usage_event();
      switch (report.report_type()) {
        // Each report type has its own logic for generating immediate
        // observations.
        case ReportDefinition::NUMERIC_AGGREGATION:
        case ReportDefinition::NUMERIC_PERF_RAW_DUMP:
        case ReportDefinition::INT_RANGE_HISTOGRAM: {
          encoder_result = encoder_->EncodeIntegerEventObservation(
              metric, report, event.day_index(),
              memory_usage_event.event_type_index(),
              memory_usage_event.component(), memory_usage_event.bytes());
          break;
        }

        default:
          return BadReportType(*event_record.metric, report);
      }
      break;
    }

    default:
      break;
  }

  if (encoder_result.status != kOK) {
    return encoder_result.status;
  }
  if (encoder_result.observation == nullptr) {
    return kOK;
  }
  return WriteObservation(*encoder_result.observation,
                          std::move(encoder_result.metadata));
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
