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
#include "config/encoding_config.h"
#include "config/metric_config.h"
#include "config/report_config.h"

namespace cobalt {
namespace analyzer {

// In the future we expect the ReportGenerator to be a separate process that
// communicates via gRPC with the ReportMaster. For Cobalt V0.1 it is
// a class that is invoked directly by the ReportMaster.
class ReportGenerator {
 public:
  ReportGenerator(std::shared_ptr<config::MetricRegistry> metrics,
                  std::shared_ptr<config::EncodingRegistry> encodings,
                  stdd::shared_ptr<store::ObservationStore> observation_store,
                  std::shared_ptr<store::ReportStore> report_store);

  // Generates an instance of the report with the given |config| for the
  // interval of days from |start_day| to |end_day|. This method does not
  // consider the date on which it is invoked and does not consider the
  // |aggregation_epoch_type| or |report_delay_days| fields of the
  // ReportConfig. It is the responsibility of the ReportMaster to schedule
  // periodic invocations of this method at appropriate times and with
  // appropriate |start_day| and |end_day| values.
  //
  // This method will read the appropriate set of Observations from the
  // ObservationStore, peform one or several analyses on the Observations,
  // and write the resulting report to the ReportStore.
  void GenerateReport(const ReportConfig& config, uint32_t start_day,
                      uint32_t end_day);

 private:

  std::shared_ptr<config::MetricRegistry> metrics_;
  std::shared_ptr<config::EncodingRegistry> encodings_;
  std::shared_ptr<store::ObservationStore> observation_store_;
  std::shared_ptr<store::ReportStore> report_store_;
};

}  // namespace analyzer
}  // namespace cobalt

#endif  // COBALT_ANALYZER_REPORT_GENERATOR_H_
