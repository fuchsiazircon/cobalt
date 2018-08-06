# Copyright 2018 The Fuchsia Authors. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.

add_library(logger
            logger.cc
            project_profile.cc)
target_link_libraries(logger
                      client_secret
                      encoder
                      encrypted_message_util
                      forculus_encrypter
                      rappor_encoder)
add_cobalt_dependencies(logger)

add_executable(logger_tests
               logger_test.cc)

target_link_libraries(logger_tests
                      logger)
add_cobalt_test_dependencies(logger_tests ${DIR_GTESTS})
add_dependencies(logger_tests build_config_parser)
