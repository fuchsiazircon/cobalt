// Copyright 2019 Zachary Bush.
//
// Licensed under the Apache License, Version 2.0 <LICENSE-APACHE or
// http://www.apache.org/licenses/LICENSE-2.0> or the MIT license
// <LICENSE-MIT or http://opensource.org/licenses/MIT>, at your
// option. This file may not be copied, modified, or distributed
// except according to those terms.

#![cfg(test)]

use {
    cobalt_client::traits::{AsEventCode, AsEventCodes},
    rustc_registry::*,
};

#[test]
fn verify_generated_traits() {
    assert_eq!((ErrorOccurredMetricDimensionStatus::Ok).as_event_code(), 0);
    assert_eq!(
        (
            GameFrameRateMetricDimensionPlayerAction::Running,
            ApplicationMemoryMetricDimensionMemoryType::Pss
        )
            .as_event_codes(),
        vec![2, 2]
    );
}
