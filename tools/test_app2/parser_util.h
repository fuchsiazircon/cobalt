// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_TOOLS_TEST_APP2_PARSER_UTIL_H_
#define COBALT_TOOLS_TEST_APP2_PARSER_UTIL_H_

#include <memory>
#include <string>
#include <vector>

#include "logger/logger.h"

namespace cobalt {

bool ParseNonNegativeInt(const std::string& str, int64_t* x);

bool ParseInt(const std::string& str, int64_t* x);

bool ParseIndex(const std::string& str, uint32_t* index);

// Parses a string of the form <part>:<value> and writes <part> into
// |part_name| and <value> into |value|.
// Returns true if and only if this succeeds.
bool ParsePartValuePair(const std::string& pair, std::string* part_name,
                        std::string* value);

CustomDimensionValue ParseCustomDimensionValue(std::string value_string);

logger::EventValuesPtr NewCustomEvent(std::vector<std::string> dimension_names,
                                      std::vector<std::string> values);

}  // namespace cobalt
#endif  // COBALT_TOOLS_TEST_APP2_PARSER_UTIL_H_
