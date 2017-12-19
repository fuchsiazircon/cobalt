# Copyright 2017 The Fuchsia Authors. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.

# A utility library for interacting with Google Cloud Storage

add_compile_options(-Wno-unused-local-typedef)
add_library(cobalt_googleapis_client
            bigquery_util.cc
            common_util.cc
            gcs_util.cc)
target_link_libraries(cobalt_googleapis_client
                      pem_util
                      google_bigquery_api
                      google_storage_api
                      googleapis_curl_http
                      googleapis_http
                      googleapis_json
                      googleapis_jsoncpp
                      googleapis_oauth2
                      googleapis_utils
                      googleapis_openssl_codec
                      googleapis_scribes
                      googleapis_http
                      googleapis_internal
                      jsoncpp
                      curl)
add_cobalt_dependencies(cobalt_googleapis_client)

add_executable(cobalt_googleapis_client_tests
               bigquery_util_test.cc
               gcs_util_test.cc)
target_link_libraries(cobalt_googleapis_client_tests
                      cobalt_googleapis_client)
add_cobalt_test_dependencies(cobalt_googleapis_client_tests
                             ${DIR_GTESTS})
