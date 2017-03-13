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

#import "tools/observation_querier/observation_querier.h"

#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include "analyzer/store/data_store.h"
#include "analyzer/store/observation_store.h"

namespace cobalt {

using analyzer::store::DataStore;
using analyzer::store::ObservationStore;

std::unique_ptr<ObservationQuerier> ObservationQuerier::CreateFromFlagsOrDie() {
  return std::unique_ptr<ObservationQuerier>();
}

ObservationQuerier::ObservationQuerier(
    std::shared_ptr<ObservationStore> observation_store,
    std::ostream* ostream) {}

void ObservationQuerier::Run() {}

// Processes a single command. The method is public so an instance of
// ObservationQuerier may be used as a library and driven from another
// program. We use this in unit tests. Returns false if an only if the
// specified command is "quit".
bool ProcessCommandLine(const std::string command_line);

}  // namespace cobalt
