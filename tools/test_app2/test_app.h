// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_TOOLS_TEST_APP2_TEST_APP_H_
#define COBALT_TOOLS_TEST_APP2_TEST_APP_H_

namespace cobalt {

// The Cobalt testing client application.
class TestApp {
 public:
  static std::unique_ptr<TestApp> CreateFromFlagsOrDie(int argc, char* argv[]);

  // Modes of operation of the Cobalt test application. An instance of
  // TestApp is in interactive mode unless set_mode() is invoked. set_mode()
  // is invoked from CreateFromFlagsOrDie() in order to set the mode to the
  // one specified by the -mode flag.
  enum Mode {
    // In this mode the TestApp is controlled via an interactive command-line
    // loop.
    kInteractive = 0,

    // In this mode the TestApp sends a single RPC to the Shuffler.
    kSendOnce = 1,

    // In this mode the TestApp loops forever generating random Observations and
    // sending many RPCs to the Shuffler.
    kAutomatic = 2
  };

  // Constructor. The |ostream| is used for emitting output in interactive mode.
  TestApp(std::shared_ptr<logger::Encoder> encoder,
          std::shared_ptr<encoder::ObservationStoreWriterInterface>
              observation_store,
          std::shared_ptr<encoder::ObservationStoreUpdateRecipient>
              update_recipient,
          std::shared_ptr<util::EncryptedMessageMaker> observation_encrypter,
          std::shared_ptr<Logger::LoggerInterface> logger,
          std::shared_ptr<Logger::ProjectContext> project_context, Mode mode,
          std::ostream* ostream);

  void set_metric(uint32_t metric_id) { metric_ = metric_id; }

  // Run() is invoked by main(). It invokes either CommandLoop(),
  // SendAndQuit(), or RunAutomatic() depending on the mode.
  void Run();

  // Processes a single command. This is used in interactive mode. The
  // method is public so an instance of TestApp may be used as a library
  // and driven from another program. We use this in unit tests.
  // Returns false if an only if the specified command is "quit".
  bool ProcessCommandLine(const std::string command_line);

 private:
  // Implements interactive mode.
  void CommandLoop();

  // Implements send-once mode.
  void SendAndQuit();

  // Implements automatic mode.
  void RunAutomatic();

  bool LogEvent(uint32_t event_type_index);

  bool ParsePositiveInt(const std::string& str, bool complain, int64_t* x);

  // The TestApp is in interactive mode unless set_mode() is invoked.
  Mode mode_ = kInteractive;
  std::shared_ptr<logger::Encoder> encoder_;
  std::shared_ptr<encoder::ObservationStoreWriterInterface> observation_store_;
  std::shared_ptr<encoder::ObservationStoreUpdateRecipient> update_recipient_;
  std::shared_ptr<util::EncryptedMessageMaker> observation_encrypter_;
  std::shared_ptr<Logger::LoggerInterface> logger_;
  std::shared_ptr<Logger::ProjectContext> project_context_;
  logger::MetricDefinition current_metric_;
  std::ostream* ostream_;
};

}  // namespace cobalt
#endif  // COBALT_TOOLS_TEST_APP2_TEST_APP_H_
