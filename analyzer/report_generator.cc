// Copyright 2016 The Fuchsia Authors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//    http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include "analyzer/report_generator.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "analyzer/analysis_coordinator.h"
#include "glog/logging.h"

namespace cobalt {
namespace analyzer {

using config::MetricRegistry;
using config::ReportRegistry;
using forculus::ForculusAnalyzer;
using store::ObservationStore;
using store::ReportStore;

namespace {
std::string ThreePartIdString(const std::string& prefix, uint32_t a, uint32_t b,
                              uint32_t c) {
  std::ostringstream stream;
  stream << prefix << "(" << a << "," << b << "," << c << ")";
  return stream.str();
}

// Returns a human-readable string that identifies the report_config_id
// within the |report_id|.
std::string ReportConfigIdString(const ReportId& report_id) {
  return ThreePartIdString("report_config_id=", report_id.customer_id(),
                           report_id.project_id(),
                           report_id.report_config_id());
}

// Returns a human-readable string that identifies the metric_id
// within the |report_id|.
std::string MetricIdString(const ReportConfig& report_config) {
  return ThreePartIdString("metric_id=", report_config.customer_id(),
                           report_config.project_id(),
                           report_config.metric_id());
}

}  // namespace

ReportGenerator::ReportGenerator(
    std::shared_ptr<MetricRegistry> metrics,
    std::shared_ptr<ReportRegistry> report_configs,
    std::shared_ptr<config::EncodingRegistry> encoding_configs,
    std::shared_ptr<ObservationStore> observation_store,
    std::shared_ptr<ReportStore> report_store)
    : metrics_(metrics),
      report_configs_(report_configs),
      encoding_configs_(encoding_configs),
      observation_store_(observation_store),
      report_store_(report_store) {}

grpc::Status ReportGenerator::GenerateReport(const ReportId& report_id) {
  // Fetch ReportMetadata
  ReportMetadata metadata;
  auto status = report_store_->GetMetadata(report_id, &metadata);
  switch (status) {
    case store::kOK:
      break;

    case store::kNotFound: {
      std::ostringstream stream;
      stream << "No report found with id=" << ReportStore::ToString(report_id);
      std::string message = stream.str();
      LOG(ERROR) << message;
      return grpc::Status(grpc::NOT_FOUND, message);
    }

    default: {
      std::ostringstream stream;
      stream << "GetMetadata failed with status=" << status
             << " for report_id=" << ReportStore::ToString(report_id);
      std::string message = stream.str();
      LOG(ERROR) << message;
      return grpc::Status(grpc::ABORTED, message);
    }
  }

  // Report must be IN_PROGRESS
  if (metadata.status() != ReportMetadata::IN_PROGRESS) {
    std::ostringstream stream;
    stream << "Report is not IN_PROGRESS" << ReportStore::ToString(report_id);
    std::string message = stream.str();
    LOG(ERROR) << message;
    return grpc::Status(grpc::FAILED_PRECONDITION, message);
  }

  // Fetch ReportConfig
  const ReportConfig* report_config =
      report_configs_->Get(report_id.customer_id(), report_id.project_id(),
                           report_id.report_config_id());
  if (!report_config) {
    std::ostringstream stream;
    stream << "Not found: " << ReportConfigIdString(report_id);
    std::string message = stream.str();
    LOG(ERROR) << message;
    return grpc::Status(grpc::NOT_FOUND, message);
  }

  // ReportConfig must be valid.
  if (report_config->variable_size() == 0) {
    std::ostringstream stream;
    stream << "Invalid ReportConfig, no varialbes. "
           << ReportConfigIdString(report_id);
    std::string message = stream.str();
    LOG(ERROR) << message;
    return grpc::Status(grpc::INVALID_ARGUMENT, message);
  }

  // Fetch Metric
  const Metric* metric =
      metrics_->Get(report_config->customer_id(), report_config->project_id(),
                    report_config->metric_id());
  if (!metric) {
    std::ostringstream stream;
    stream << "Not found: " << MetricIdString(*report_config);
    std::string message = stream.str();
    LOG(ERROR) << message;
    return grpc::Status(grpc::NOT_FOUND, message);
  }

  // Determine which variable slice we are doing and create coresponding
  // metric parts vector.
  std::vector<std::string> parts;

  switch (report_id.variable_slice()) {
    case VARIABLE_1:
      parts.emplace_back(report_config->variable(0).metric_part());
      break;
    case VARIABLE_2:
      if (!(report_config->variable_size() >= 2)) {
        std::ostringstream stream;
        stream << "Invalid arguments: report_id.variable_slice specifies "
                  "VARIABLE_2 but "
                  "ReportConfig has only one variable. "
               << ReportConfigIdString(report_id)
               << " report_id=" << ReportStore::ToString(report_id);
        std::string message = stream.str();
        LOG(ERROR) << message;
        return grpc::Status(grpc::INVALID_ARGUMENT, message);
      }
      parts.emplace_back(report_config->variable(1).metric_part());
      break;
    case JOINT: {
      std::ostringstream stream;
      if (!(report_config->variable_size() >= 2)) {
        stream << "Invalid arguments: report_id.variable_slice specifies JOINT "
                  "but ReportConfig has only one variable. "
               << ReportConfigIdString(report_id)
               << " report_id=" << ReportStore::ToString(report_id);
        std::string message = stream.str();
        LOG(ERROR) << message;
        return grpc::Status(grpc::INVALID_ARGUMENT, message);
      }

      stream << "JOINT report processing not currently implemented "
             << ReportConfigIdString(report_id);
      std::string message = stream.str();
      LOG(ERROR) << message;
      return grpc::Status(grpc::UNIMPLEMENTED, message);
    }
    default:
      LOG(FATAL) << "Unexpected value for enum variable_slice: "
                 << report_id.variable_slice();
  }

  // Check that each of the part names are valid.
  for (auto& part : parts) {
    if (metric->parts().find(part) == metric->parts().end()) {
      std::ostringstream stream;
      stream << "Invalid ReportConfig: variable part name " << part
             << " is not the name of a part of the metric "
             << MetricIdString(*report_config);
      std::string message = stream.str();
      LOG(ERROR) << message;
      return grpc::Status(grpc::INVALID_ARGUMENT, message);
    }
  }

  return RunSinglePartReport(report_id, *report_config, *metric,
                             std::move(parts), metadata.first_day_index(),
                             metadata.last_day_index());
}

grpc::Status ReportGenerator::RunSinglePartReport(
    const ReportId& report_id, const ReportConfig& report_config,
    const Metric& metric, std::vector<std::string> single_part,
    uint32_t start_day_index, uint32_t end_day_index) {
  CHECK(single_part.size() == 1);
  const std::string& part_name = single_part[0];
  uint32_t customer_id = report_config.customer_id();
  uint32_t project_id = report_config.project_id();
  uint32_t metric_id = report_config.metric_id();

  // Construct the AnalysisCooridantor.
  AnalysisCoordinator analysis_coordinator(report_id, encoding_configs_);

  // We query the ObservationStore for the relevant ObservationParts.
  store::ObservationStore::QueryResponse query_response;
  query_response.pagination_token = "";
  // We iteratively query in batches of size 1000.
  static const size_t kMaxResultsPerIteration = 1000;
  do {
    query_response = observation_store_->QueryObservations(
        customer_id, project_id, metric_id, start_day_index, end_day_index,
        single_part, kMaxResultsPerIteration, query_response.pagination_token);

    if (query_response.status != store::kOK) {
      std::ostringstream stream;
      stream << "QueryObservations failed with status=" << query_response.status
             << " for report_id=" << ReportStore::ToString(report_id)
             << " part=" << part_name;
      std::string message = stream.str();
      LOG(ERROR) << message;
      return grpc::Status(grpc::ABORTED, message);
    }

    // Iterate through the received batch.
    for (const auto& query_result : query_response.results) {
      CHECK(query_result.observation.parts_size() == 1);
      const auto& observation_part =
          query_result.observation.parts().at(part_name);
      // Add each ObservationPart to the AnalysisCoordinator.
      analysis_coordinator.AddObservationPart(query_result.day_index,
                                              observation_part);
    }
  } while (!query_response.pagination_token.empty());

  return grpc::Status::OK;
}

/*

  LOG(INFO) << "Running report " << config.name();

  // As we process observations, we store results in analyzers_
  analyzers_.clear();

  // TODO(rudominer) Compute the real start and end day indices based on
  the
  // |aggregation_epoch_type|. For now we use [0, infinity)
  uint32_t start_day_index = 0;
  uint32_t end_day_index = UINT32_MAX;
  // TODO(rudominer) Build the parts vector from the |variable| field.
  // For now we use an empty parts vector indicating we want all parts.
  std::vector<std::string> parts;
  size_t max_results = 1000;
  ObservationMetadata metadata;
  metadata.set_customer_id(config.customer_id());
  metadata.set_project_id(config.project_id());
  metadata.set_metric_id(config.metric_id());

  store::ObservationStore::QueryResponse query_response;
  query_response.pagination_token = "";
  do {
    query_response = observation_store_->QueryObservations(
        config.customer_id(), config.project_id(), config.metric_id(),
        start_day_index, end_day_index, parts, max_results,
        query_response.pagination_token);

    if (query_response.status != store::kOK) {
      LOG(ERROR) << "QueryObservations() error: " <<
  query_response.status;
      return;
    }

    LOG(INFO) << "Observations found: " << query_response.results.size();

    for (const auto& query_result : query_response.results) {
      metadata.set_day_index(query_result.day_index);
      // Process the observation.  This will populate analyzers_.
      ProcessObservation(config, metadata, query_result.observation);
    }
  } while (!query_response.pagination_token.empty());

  // See what results are available.
  for (auto& analyzer : analyzers_) {
    ForculusAnalyzer& forculus = *analyzer.second;
    auto results = forculus.TakeResults();

    for (auto& result : results) {
      LOG(INFO) << "Found plain-text:" << result.first;
    }
  }


void ReportGenerator::ProcessObservation(const ReportConfig& config,
                                         const ObservationMetadata& metadata,
                                         const Observation& observation) {
  // Figure out which metric we're dealing with.
  const Metric* const metric = metrics_->Get(
      config.customer_id(), config.project_id(), metadata.metric_id());

  if (!metric) {
    LOG(ERROR) << "Can't find metric ID " << metadata.metric_id()
               << " for customer " << config.customer_id() << " project "
               << config.project_id();
    return;
  }

  // Process all the parts.
  for (const auto& i : observation.parts()) {
    const std::string& name = i.first;
    const ObservationPart& part = i.second;

    // Check that the part name is expected.
    if (metric->parts().find(name) == metric->parts().end()) {
      LOG(ERROR) << "Unknown part name: " << name;
      continue;
    }

    // Figure out how the part is encoded.
    uint32_t eid = part.encoding_config_id();
    const EncodingConfig* const enc =
        encodings_->Get(config.customer_id(), config.project_id(), eid);

    if (!enc) {
      LOG(ERROR) << "Unknown encoding: " << eid;
      continue;
    }

    // XXX only support forculus for now.
    if (!enc->has_forculus()) {
      LOG(ERROR) << "Unsupported encoding: " << eid;
      continue;
    }

    // Grab the decoder.
    ForculusAnalyzer* forculus;
    auto iter = analyzers_.find(eid);

    if (iter != analyzers_.end()) {
      forculus = iter->second.get();
    } else {
      ForculusConfig forculus_conf;

      forculus_conf.set_threshold(enc->forculus().threshold());

      forculus = new ForculusAnalyzer(forculus_conf);
      analyzers_[eid] = std::unique_ptr<ForculusAnalyzer>(forculus);
    }

    if (!forculus->AddObservation(metadata.day_index(), part.forculus())) {
      LOG(ERROR) << "Can't add observation";
      continue;
    }
  }

  if (observation.parts().size() != metric->parts().size()) {
    VLOG(1) << "Not all parts present in observation";
  }
}
*/

}  // namespace analyzer
}  // namespace cobalt
