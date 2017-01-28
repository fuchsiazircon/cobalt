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

#ifndef COBALT_ANALYZER_REPORT_MASTER_H_
#define COBALT_ANALYZER_REPORT_MASTER_H_

#include <atomic>
#include <memory>

#include "analyzer/store/observation_store.h"
#include "analyzer/store/report_store.h"
#include "config/encoding_config.h"
#include "config/metric_config.h"
#include "config/report_config.h"

namespace cobalt {
namespace analyzer {

class ReportMaster {
 public:
  explicit ReportMaster(std::shared_ptr<store::DataStore> store);

  void Start(std::atomic<bool>* shut_down);

 private:
  void load_configuration();
  void run_reports();

  std::shared_ptr<config::MetricRegistry> metrics_;
  std::shared_ptr<config::ReportRegistry> report_configs_;
  std::shared_ptr<config::EncodingRegistry> encodings_;
  std::shared_ptr<store::DataStore> store_;
  std::shared_ptr<store::ObservationStore> observation_store_;
  std::shared_ptr<store::ReportStore> report_store_;
};

// This function is the main function for the ReportMaster's thread. In the
// future the ReportMaster will be a separate process and this will be
// replaced by the process's main. This call blocks until |shut_down| is set
// to true.
void ReportMasterMain(std::atomic<bool>* shut_down);

}  // namespace analyzer
}  // namespace cobalt

#endif  // COBALT_ANALYZER_REPORT_MASTER_H_
