# Copyright 2018 The Fuchsia Authors. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.

# Build file for the Cobalt client-side library.
add_library(timer
            timer.cc)
add_cobalt_dependencies(timer)

# Build the tests
add_executable(client_timer_tests
               timer_test.cc)
target_link_libraries(client_timer_tests timer)
add_cobalt_test_dependencies(client_timer_tests ${DIR_GTESTS})