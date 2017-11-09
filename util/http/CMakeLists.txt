# Copyright 2017 The Fuchsia Authors. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.

set_source_files_properties(${COBALT_PROTO_SRCS} PROPERTIES GENERATED TRUE)

add_library(http_util
            http_util.cc)
target_link_libraries(http_util
                      google_storage_api
                      googleapis_curl_http
                      googleapis_http
                      googleapis_internal
                      googleapis_json
                      googleapis_jsoncpp
                      googleapis_jsonplayback
                      googleapis_oauth2
                      googleapis_openssl_codec
                      googleapis_scribes
                      googleapis_utils
                      curl
                      jsoncpp)
add_cobalt_dependencies(http_util)

add_executable(http_util_tests
               http_util_test.cc)
target_link_libraries(http_util_tests
                      http_util
                      curl)
add_cobalt_test_dependencies(http_util_tests
                             ${DIR_GTESTS})
