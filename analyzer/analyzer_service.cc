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

// The analyzer collector process receives reports via gRPC and stores them
// persistently.

#include "analyzer/analyzer_service.h"

#include <gflags/gflags.h>
#include <glog/logging.h>

#include <string>

#include "./observation.pb.h"
#include "analyzer/store/bigtable_store.h"
#include "analyzer/store/data_store.h"

namespace cobalt {
namespace analyzer {

DEFINE_int32(port, 0, "The port that the Analyzer Service should listen on.");
DEFINE_string(ssl_cert_info, "", "TBD: Some info about SSL Certificates.");

std::unique_ptr<AnalyzerServiceImpl>
AnalyzerServiceImpl::CreateFromFlagsOrDie() {
  auto store = store::BigtableStore::CreateFromFlagsOrDie();
  CHECK(FLAGS_port);
  std::shared_ptr<grpc::ServerCredentials> server_credentials;
  if (FLAGS_ssl_cert_info.empty()) {
    server_credentials = grpc::InsecureServerCredentials();
  } else {
    grpc::SslServerCredentialsOptions options;
    // TODO(rudominer) Set up options based on FLAGS_ssl_cert_info.
    server_credentials = grpc::SslServerCredentials(options);
  }
  return std::unique_ptr<AnalyzerServiceImpl>(
      new AnalyzerServiceImpl(store, FLAGS_port, server_credentials));
}

AnalyzerServiceImpl::AnalyzerServiceImpl(
    std::shared_ptr<store::DataStore> store, int port,
    std::shared_ptr<grpc::ServerCredentials> server_credentials)
    : observation_store_(new store::ObservationStore(store)),
      port_(port),
      server_credentials_(server_credentials) {}

void AnalyzerServiceImpl::Start() {
  grpc::ServerBuilder builder;
  char local_address[1024];
  // We use 0.0.0.0 to indicate the wildcard interface.
  snprintf(local_address, sizeof(local_address), "0.0.0.0:%d", port_);
  int selected_port = 0;
  builder.AddListeningPort(local_address, server_credentials_, &selected_port);
  CHECK(selected_port);
  if (selected_port != port_) {
    LOG(WARNING) << "Requested port = " << port_
                 << ". Selected port = " << selected_port;
    port_ = selected_port;
  }
  builder.RegisterService(this);

  server_ = builder.BuildAndStart();
  LOG(INFO) << "Starting Analyzer service on port " << port_;
}

void AnalyzerServiceImpl::Shutdown() { server_->Shutdown(); }

void AnalyzerServiceImpl::Wait() { server_->Wait(); }

grpc::Status AnalyzerServiceImpl::AddObservations(
    grpc::ServerContext* context, const ObservationBatch* request,
    google::protobuf::Empty* response) {
  // Add a row for every observation
  for (const EncryptedMessage& em : request->encrypted_observation()) {
    Observation observation;
    ParseEncryptedObservation(&observation, em);
    observation_store_->AddObservation(request->meta_data(), observation);
  }

  return grpc::Status::OK;
}

bool AnalyzerServiceImpl::ParseEncryptedObservation(
    Observation* observation, const EncryptedMessage& em) {
  // TODO(rudominer) Actually perform a decryption when bytes is encrypted.
  return observation->ParseFromString(em.ciphertext());
}

}  // namespace analyzer
}  // namespace cobalt
