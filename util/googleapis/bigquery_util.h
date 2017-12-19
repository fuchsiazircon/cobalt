// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_UTIL_GOOGLEAPIS_BIGQUERY_UTIL_H_
#define COBALT_UTIL_GOOGLEAPIS_BIGQUERY_UTIL_H_

#include <memory>
#include <string>
#include <vector>

#include "./observation.pb.h"

namespace cobalt {
namespace util {
namespace googleapis {

struct BigqueryRow {
  std::string row_id;
  std::vector<cobalt::ValuePart> values;
};

// A utility for working with Bigquery.
//
// Usage:
//   - construct an instance of BigqueryUtil
//   - Invoke one of the two Init..() methods.
//   - Invoke Ping() once.
//   - Repeatedly invoke InsertRows().
class BigqueryUtil {
 public:
  BigqueryUtil();
  ~BigqueryUtil();

  // Initializes this instance using default file paths for the CA root
  // certificates and service account json.
  //
  // The path to the CA root cert file is read from the environment varialbe
  // "GRPC_DEFAULT_SSL_ROOTS_FILE_PATH". The path to the service account
  // json file is read from the environment variable
  // "GOOGLE_APPLICATION_CREDENTIALS".
  //
  // Returns true on success. On failure, logs an Error and returns false.
  // If this method returns false, do not continue to use this instance.
  // Discard this instance and try again.
  bool InitFromDefaultPaths();

  // Initializes this instance by reading the CA root certificates and
  // service account json from the given paths.
  //
  // Returns true on success. On failure, logs an Error and returns false.
  // If this method returns false, do not continue to use this instance.
  // Discard this instance and try again.
  //
  // ca_certs_path. The path to a file containing a PEM encoding of CA root
  // certificates.
  //
  // service_account_json_path. The path to a json file containg a Google
  // service account private key.
  bool Init(const std::string ca_certs_path,
            const std::string& service_account_json_path);

  bool InsertRows(const std::string& project_id, const std::string& dataset_id,
                  const std::string& table_id,
                  const std::vector<std::string>& column_names,
                  const std::vector<BigqueryRow>& rows);

  bool Ping(const std::string& project_id, const std::string& dataset_id,
            const std::string& table_id);

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace googleapis
}  // namespace util
}  // namespace cobalt

#endif  // COBALT_UTIL_GOOGLEAPIS_BIGQUERY_UTIL_H_
