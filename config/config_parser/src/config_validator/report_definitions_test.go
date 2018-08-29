// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

package config_validator

import (
	"config"
	"testing"
)

func TestValidateReportMetricTypePair(t *testing.T) {
	if err := metricReportTypePairValid(config.MetricDefinition_EVENT_OCCURRED, config.ReportDefinition_SIMPLE_OCCURRENCE_COUNT); err != nil {
		t.Errorf(err)
	}
}
