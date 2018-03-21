# Copyright 2018 The Fuchsia Authors. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.

# validator library contains the common configuration validation code to be used
# across cobalt.
add_library(validator valid_cobalt_config.cc encodings.cc rappor/valid_rappor_config.cc)
add_cobalt_dependencies(validator)
target_link_libraries(validator tensorflow_statusor status)

add_executable(validation_tests rappor/valid_rappor_config_test.cc)
target_link_libraries(validation_tests validator)
add_cobalt_test_dependencies(validation_tests ${DIR_GTESTS})

add_executable(validate validate_main.cc)
target_link_libraries(validate validator)
