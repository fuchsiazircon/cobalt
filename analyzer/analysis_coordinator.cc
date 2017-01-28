// Copyright 2017 The Fuchsia Authors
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

#include "analyzer/analysis_coordinator.h"

#include "glog/logging.h"

namespace cobalt {
namespace analyzer {

using config::EncodingRegistry;
using config::MetricRegistry;
using config::ReportRegistry;
using forculus::ForculusAnalyzer;
using store::ObservationStore;
using store::ReportStore;

namespace {
// Checks that the type of encoding used by the observation_part is the
// one specified by the encoding_config.
bool CheckConsistent(const EncodingConfig& encoding_config,
                     const ObservationPart& observation_part,
                     const ReportId& report_id) {
  bool consistent = true;
  switch (observation_part.value_case()) {
    case ObservationPart::kForculus:
      consistent = encoding_config.has_forculus();
      break;
    case ObservationPart::kBasicRappor:
      consistent = encoding_config.has_basic_rappor();
      break;
    case ObservationPart::kRappor:
      consistent = encoding_config.has_rappor();
      break;
    default:
      LOG(FATAL) << "Unexpected case " << observation_part.value_case();
  }
  if (!consistent) {
    LOG(ERROR) << "Bad ObservationPart! Value uses encoding "
               << observation_part.value_case() << " but "
               << encoding_config.config_case() << " expected."
               << " For report_id=" << ReportStore::ToString(report_id);
  }

  return consistent;
}

class ForuculusAnalysisEngine : public AnalysisEngine {
  bool AddObservationPart(uint32_t day_index,
                          const ObservationPart& obs) override {
    return false;
  }
};

class RapporAnalysisEngine : public AnalysisEngine {
  bool AddObservationPart(uint32_t day_index,
                          const ObservationPart& obs) override {
    return false;
  }
};

class BasicRapporAnalysisEngine : public AnalysisEngine {
  bool AddObservationPart(uint32_t day_index,
                          const ObservationPart& obs) override {
    return false;
  }
};

}  // namespace

AnalysisCoordinator::AnalysisCoordinator(
    const ReportId& report_id,
    std::shared_ptr<EncodingRegistry> encoding_configs)
    : report_id_(report_id),
      customer_id_(report_id.customer_id()),
      project_id_(report_id.project_id()),
      encoding_configs_(encoding_configs) {}

bool AnalysisCoordinator::AddObservationPart(uint32_t day_index,
                                             const ObservationPart& obs) {
  AnalysisEngine* engine = GetEngine(obs);
  if (!engine) {
    return false;
  }
  return engine->AddObservationPart(day_index, obs);
}

AnalysisEngine* AnalysisCoordinator::GetEngine(
    const ObservationPart& observation_part) {
  uint32_t encoding_config_id = observation_part.encoding_config_id();
  const EncodingConfig* encoding_config =
      encoding_configs_->Get(customer_id_, project_id_, encoding_config_id);
  if (!encoding_config) {
    LOG(ERROR) << "Bad ObservationPart! Contains invalid encoding_config_id "
               << encoding_config_id
               << " for report_id=" << ReportStore::ToString(report_id_);
    return nullptr;
  }
  if (!CheckConsistent(*encoding_config, observation_part, report_id_)) {
    return nullptr;
  }

  auto iter = engines_.find(encoding_config_id);
  if (iter != engines_.end()) {
    return iter->second.get();
  }
  engines_[encoding_config_id] = AnalysisEngine::New(encoding_config);

  return nullptr;
}

std::unique_ptr<AnalysisEngine> AnalysisEngine::New(
    const EncodingConfig* encoding_config) {
  switch (encoding_config->config_case()) {
    case EncodingConfig::kForculus:
      return std::unique_ptr<AnalysisEngine>(new ForuculusAnalysisEngine);
    case EncodingConfig::kRappor:
      return std::unique_ptr<AnalysisEngine>(new RapporAnalysisEngine);
    case EncodingConfig::kBasicRappor:
      return std::unique_ptr<AnalysisEngine>(new BasicRapporAnalysisEngine);
    default:
      LOG(FATAL) << "Unexpected EncodingConfig type "
                 << encoding_config->config_case();
  }
}

}  // namespace analyzer
}  // namespace cobalt
