// Copyright 2021 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

//! Strong types for use with the rust client library code.
#[derive(Copy, Clone, Hash, Eq, PartialEq, Ord, PartialOrd)]
struct MetricId(u32);

impl From<u32> for MetricId {
    fn from(value: u32) -> Self {
        Self(value)
    }
}

impl Into<u32> for MetricId {
    fn into(self) -> u32 {
        self.0
    }
}
