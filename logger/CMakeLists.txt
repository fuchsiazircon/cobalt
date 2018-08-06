# Copyright 2018 The Fuchsia Authors. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.


# encoder library
add_library(logger.cc
            project_profile.cc)

add_executable(logger_tests
               logger_test.cc)
