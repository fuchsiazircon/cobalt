// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "tools/test_app2/test_app.h"

#include <libgen.h>

#include <chrono>
#include <fstream>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "./observation.pb.h"
#include "analyzer/analyzer_service/analyzer.grpc.pb.h"
#include "config/cobalt_config.pb.h"
#include "config/encoding_config.h"
#include "encoder/encoder.h"
#include "encoder/envelope_maker.h"
#include "encoder/memory_observation_store.h"
#include "encoder/project_context.h"
#include "encoder/send_retryer.h"
#include "encoder/shuffler_client.h"
#include "gflags/gflags.h"
#include "glog/logging.h"
#include "grpc++/grpc++.h"
#include "util/clearcut/curl_http_client.h"
#include "util/pem_util.h"

namespace cobalt {

using analyzer::Analyzer;
using config::EncodingRegistry;
using config::MetricRegistry;
using encoder::ClearcutV1ShippingManager;
using encoder::ClientSecret;
using encoder::Encoder;
using encoder::EnvelopeMaker;
using encoder::LegacyShippingManager;
using encoder::MemoryObservationStore;
using encoder::ObservationStore;
using encoder::ObservationStoreDispatcher;
using encoder::ProjectContext;
using encoder::send_retryer::SendRetryer;
using encoder::ShippingDispatcher;
using encoder::ShippingManager;
using encoder::ShufflerClient;
using encoder::ShufflerClientInterface;
using encoder::SystemData;
using google::protobuf::Empty;
using grpc::Channel;
using grpc::ClientContext;
using grpc::Status;
using shuffler::Shuffler;
using util::EncryptedMessageMaker;
using util::PemUtil;

// There are three modes of operation of the Cobalt TestClient program
// determined by the value of this flag.
// - interactive: The program runs an interactive command-loop.
// - send-once: The program sends a single Envelope described by flags.
// - automatic: The program runs forever sending many Envelopes with randomly
//              generated values.
//
// This flag is read in CreateFromFlagsOrDie() and used to invoke
// set_mode().
DEFINE_string(mode, "interactive",
              "This program may be used in 3 modes: 'interactive', "
              "'send-once', 'automatic'");

std::unique_ptr<TestApp> TestApp::CreateFromFlagsOrDie(int argc, char* argv[]) {
  std::string config_bin_proto_path = FLAGS_config_bin_proto_path;
  // If no path is given, try to deduce it from the binary location.
  if (config_bin_proto_path == "") {
    config_bin_proto_path = FindCobaltConfigProto(argv);
  }
  std::shared_ptr<encoder::ProjectContext> project_context =
      LoadProjectContext(config_bin_proto_path);

  auto test_app = std::make_unique<TestApp>(
      encoder, observation_store, update_recipient, observation_encrypter,
      logger, project_context, mode, &std::cout);
  test_app->set_metric(FLAGS_metric);
  return test_app;
}

TestApp::TestApp(
    std::shared_ptr<logger::Encoder> encoder,
    std::shared_ptr<encoder::ObservationStoreWriterInterface> observation_store,
    std::shared_ptr<encoder::ObservationStoreUpdateRecipient> update_recipient,
    std::shared_ptr<util::EncryptedMessageMaker> observation_encrypter,
    std::shared_ptr<Logger::LoggerInterface> logger,
    std::shared_ptr<Logger::ProjectContext> project_context, Mode mode,
    std::ostream* ostream)
    : encoder_(encoder),
      observation_store_(observation_store),
      update_recipient_(update_recipient),
      observation_encrypter_(observation_encrypter),
      logger_(logger),
      project_context_(project_context),
      ostream_(ostream) {}

bool TestApp::ProcessCommand(const std::vector<std::string>& command) {
  if (command.empty()) {
    return true;
  }

  if (command[0] == "help") {
    PrintHelp(ostream_);
    return true;
  }

  if (command[0] == "log") {
    Log(command);
    return true;
  }

  if (command[0] == "ls") {
    ListParameters();
    return true;
  }

  if (command[0] == "send") {
    Send(command);
    return true;
  }

  if (command[0] == "set") {
    SetParameter(command);
    return true;
  }

  if (command[0] == "show") {
    Show(command);
    return true;
  }

  if (command[0] == "quit") {
    return false;
  }

  *ostream_ << "Unrecognized command: " << command[0] << std::endl;

  return true;
}

// We know that command[0] = "log"
void TestApp::Log(const std::vector<std::string>& command) {
  if (command.size() < 2) {
    *ostream_ << "Malformed log command. Expected <num> argument after 'log'."
              << std::endl;
    return;
  }

  int64_t num_clients;
  if (!ParseInt(command[1], true, &num_clients)) {
    return;
  }
  if (num_clients <= 0) {
    *ostream_ << "Malformed log command. <num> must be positive: "
              << num_clients << std::endl;
    return;
  }

  if (command.size() < 3) {
    *ostream_ << "Malformed log command. Expected log method to be specified "
                 "after <num>."
              << std::endl;
    return;
  }

  if (command[2] == "event") {
    LogEvent(const std::vector<std::string>& command)
  }

  *ostream_ << "Unrecognized log method specified: " << command[2] << std::endl;
  return;
}

// We know that command[0] = "log", command[1] = <num_clients>
void TestApp::LogEvent(uint64_t num_clients,
                       const std::vector<std::string>& command) {
  if (command.size() !3) {
    *ostream_ << "Malformed log event command. Expected exactly one more "
                 "argument for <event_type_index>."
              << std::endl;
    return;
  }

  int64_t event_type_index;
  if (!ParseInt(command[2], true, &event_type_index)) {
    return;
  }
  if (event_type_index < 0) {
    *ostream_ << "Malformed log event command. <event_type_index> must be "
                 "non-negative: "
              << event_type_index << std::endl;
    return;
  }

  LogEvent(num_clients, event_type_index);
}

void TestApp::LogEvent(size_t num_clients, uint32_t event_type_index) {
  for (size_t i = 0; i < num_clients; i++) {
    // TODO(rudominer) Update the client secret each time through the loop.
    auto result = logger_->LogEvent(metric_name_, event_type_index);
    if (result.status != Logger::kOK) {
      LOG(ERROR) << "LogEvent() failed with status " << result.status
                 << ". metric=" << metric_name
                 << ". event_type_index=" << event_type_index;
      break;
    }
  }
}

bool TestApp::ParseInt(const std::string& str, bool complain, int64_t* x) {
  CHECK(x);
  std::istringstream iss(str);
  iss >> *x;
  char c;
  if (iss.fail() || iss.get(c)) {
    if (complain) {
      if (mode_ == kInteractive) {
        *ostream_ << "Expected positive integer instead of " << str << "."
                  << std::endl;
      } else {
        LOG(ERROR) << "Expected positive integer instead of " << str;
      }
    }
    return false;
  }
  return true;
}

}  // namespace cobalt
