# Copyright 2018 The Fuchsia Authors. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.

add_executable(tink_tests
               tink_test.cc)
target_link_libraries(tink_tests
                      cobalt_crypto
                      tink_foo)
add_cobalt_test_dependencies(tink_tests ${DIR_GTESTS})
