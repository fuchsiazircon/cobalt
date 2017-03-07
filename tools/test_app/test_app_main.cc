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

#import "tools/test_app/test_app.h"

#include "gflags/gflags.h"
#include "glog/logging.h"

namespace cobalt {

DECLARE_bool(interactive);

}  // namespace cobalt

int main(int argc, char* argv[]) {
  google::InitGoogleLogging(argv[0]);
  google::SetUsageMessage(
      "Cobalt test client. Enters an interactive command loop if "
      "--interactive=true. Else encodes the values specified by the flags, "
      "sends observations to either the Shuffler or the Analyzer, and quits.");
  google::ParseCommandLineFlags(&argc, &argv, true);

  cobalt::TestApp app;
  app.Initialize(argc, argv);

  if (cobalt::FLAGS_interactive) {
    app.CommandLoop();
  } else {
    app.SendAndQuit();
  }

  exit(0);
}
