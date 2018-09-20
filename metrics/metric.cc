// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <iostream>

#include "metrics/metric.h"

namespace cobalt {
namespace metrics {
using std::string;

Metric::Metric(const string &name, int64_t value)
    : name_(name), value_(value) {}

string Metric::GetName() const { return name_; }

void Metric::Add(int64_t value) { value_ += value; }
void Metric::Set(int64_t value) { value_ = value; }

}  // namespace metrics
}  // namespace cobalt
