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

#ifndef COBALT_ANALYZER_ANALYSIS_COORDINATOR_H_
#define COBALT_ANALYZER_ANALYSIS_COORDINATOR_H_

#include "./encrypted_message.pb.h"
#include "./observation.pb.h"
#include "algorithms/forculus/forculus_analyzer.h"
#include "analyzer/store/observation_store.h"
#include "analyzer/store/report_store.h"
#include "config/encoding_config.h"
#include "config/metric_config.h"
#include "config/report_config.h"

namespace cobalt {
namespace analyzer {

class AnalysisEngine;

class AnalysisCoordinator {
 public:
  AnalysisCoordinator(
      const ReportId& report_id,
      std::shared_ptr<config::EncodingRegistry> encoding_configs);

  bool AddObservationPart(uint32_t day_index, const ObservationPart& obs);

 private:
  AnalysisEngine* GetEngine(const ObservationPart& observation_part);

  ReportId report_id_;
  uint32_t customer_id_, project_id_;
  std::map<uint32_t, std::unique_ptr<AnalysisEngine>> engines_;
  std::shared_ptr<config::EncodingRegistry> encoding_configs_;
};

class AnalysisEngine {
 public:
  static std::unique_ptr<AnalysisEngine> New(const EncodingConfig* encoding_config);

  virtual bool AddObservationPart(uint32_t day_index, const ObservationPart& obs) = 0;
};

}  // namespace analyzer
}  // namespace cobalt
#endif  // COBALT_ANALYZER_ANALYSIS_COORDINATOR_H_
