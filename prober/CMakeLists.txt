# Copyright 2018 The Fuchsia Authors. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.

# Build prober exececutable
set(PROBER_BIN "${CMAKE_BINARY_DIR}/prober/prober")

add_custom_command(OUTPUT ${PROBER_BIN}
    # Compiles shuffler_main and all its dependencies
    COMMAND ${GO_BIN} build -o ${PROBER_BIN}
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/prober_main.go
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# Build shuffler target
add_custom_target(prober_all ALL
    DEPENDS ${PROBER_BIN}
)
