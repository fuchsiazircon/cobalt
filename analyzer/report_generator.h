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

#ifndef COBALT_ANALYZER_REPORT_GENERATOR_H_
#define COBALT_ANALYZER_REPORT_GENERATOR_H_

#include <map>
#include <memory>

#include "./encrypted_message.pb.h"
#include "./observation.pb.h"
#include "algorithms/forculus/forculus_analyzer.h"
#include "analyzer/store/observation_store.h"
#include "analyzer/store/report_store.h"
#include "config/encoding_config.h"
#include "config/metric_config.h"
#include "config/report_config.h"
#include "grpc++/grpc++.h"

namespace cobalt {
namespace analyzer {

// In Cobalt V0.1 ReportGenerator is a singleton, single-threaded object
// owned by the ReportMaster. In later versions of Cobalt ReportGenerator
// will be a separate service.
class ReportGenerator {
 public:
  ReportGenerator(std::shared_ptr<config::MetricRegistry> metrics,
                  std::shared_ptr<config::ReportRegistry> report_configs,
                  std::shared_ptr<config::EncodingRegistry> encodings,
                  std::shared_ptr<store::ObservationStore> observation_store,
                  std::shared_ptr<store::ReportStore> report_store);

  // Requests that the ReportGenerator generate the report with the given
  // |report_id|. This method should be invoked by the ReportMaster after
  // the ReportMaster invokes ReportStore::StartNewReport(). The ReportGenerator
  // will query the ReportMetadata from the ReportStore before generating
  // the report. The ReportMetadata must indicate that the report is in the
  // IN_PROGRESS state. The |first_day_index| and |last_day_indexS| from the
  // ReportMetadata determine the range of day indices over which analysis
  // will be performed.
  //
  // The ReportGenerator will write the output of the analysis into the
  // ReportStore via the method ReportStore::AddReportRows().
  //
  // This method will return when the report generation is complete. It is then
  // the responsibility of the caller (i.e. the ReportMaster) to finish
  // the report by invoking ReportStore::EndReport().
  //
  // The returned status will be OK if the report was generated successfully
  // or an error status otherwise.
  grpc::Status GenerateReport(const ReportId& report_id);

 private:
  // Generates the report with the given |report_config|, performing the
  // analysis over the period [first_day_index, last_day_index].
  // The |report_id| is used to write the results into the ReportStore.
  grpc::Status GenerateSingleVariableReport(const ReportId& report_id,
                              const ReportConfig& report_config,
                              uint32_t start_day_index,
                              uint32_t end_day_index);

  void ProcessObservation(const ReportConfig& config,
                          const ObservationMetadata& metadata,
                          const Observation& observation);

  std::shared_ptr<config::MetricRegistry> metrics_;
  std::shared_ptr<config::ReportRegistry> report_configs_;
  std::shared_ptr<config::EncodingRegistry> encodings_;
  std::shared_ptr<store::ObservationStore> observation_store_;
  std::shared_ptr<store::ReportStore> report_store_;

  // Reports are run serially per (customer, project, metric) triple.  Each
  // observation though can be encoded using different encodings.  We keep track
  // of all these encodings here.
  // key: id of encoding ; value: analyzer.
  // For now, only forculus is supported.
  std::map<uint32_t, std::unique_ptr<forculus::ForculusAnalyzer>> analyzers_;
};

}  // namespace analyzer
}  // namespace cobalt

#endif  // COBALT_ANALYZER_REPORT_GENERATOR_H_
