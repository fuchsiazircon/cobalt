# Copyright 2017 The Fuchsia Authors
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#    http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

set(CONFIG_PB_GO "${CMAKE_BINARY_DIR}/go-proto-gen/src/config/config.pb.go")

set_source_files_properties(${CONFIG_PB_GO} PROPERTIES GENERATED TRUE)

# Build report client binary.
set(CONFIG_PARSER_BINARY "${CMAKE_BINARY_DIR}/config_parser")
add_custom_command(OUTPUT ${CONFIG_PARSER_BINARY}
    # Compiles config_parser_main and all its dependencies
    COMMAND ${GO_BIN} build -o ${CONFIG_PARSER_BINARY}# config_parser_main.go
    DEPENDS ${CONFIG_PB_GO}
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/config_parser_main.go
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# Force the build to occur.
add_custom_target(build_config_parser ALL
  DEPENDS ${CONFIG_PARSER_BINARY}
)
