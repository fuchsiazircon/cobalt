// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

package config_validator

import (
	"config"
	"fmt"
)

var allowedReportTypes = map[config.MetricDefinition_MetricType]map[config.ReportDefinition_ReportType]bool{
	config.MetricDefinition_EVENT_OCCURRED: map[config.ReportDefinition_ReportType]bool{
		config.ReportDefinition_SIMPLE_OCCURRENCE_COUNT: true,
	},
	config.MetricDefinition_EVENT_COUNT: map[config.ReportDefinition_ReportType]bool{
		config.ReportDefinition_EVENT_COMPONENT_OCCURRENCE_COUNT: true,
	},
	config.MetricDefinition_ELAPSED_TIME: map[config.ReportDefinition_ReportType]bool{
		config.ReportDefinition_NUMERIC_AGGREGATION:   true,
		config.ReportDefinition_INT_RANGE_HISTOGRAM:   true,
		config.ReportDefinition_NUMERIC_PERF_RAW_DUMP: true,
	},
	config.MetricDefinition_FRAME_RATE: map[config.ReportDefinition_ReportType]bool{
		config.ReportDefinition_NUMERIC_AGGREGATION:   true,
		config.ReportDefinition_INT_RANGE_HISTOGRAM:   true,
		config.ReportDefinition_NUMERIC_PERF_RAW_DUMP: true,
	},
	config.MetricDefinition_MEMORY_USAGE: map[config.ReportDefinition_ReportType]bool{
		config.ReportDefinition_NUMERIC_AGGREGATION:   true,
		config.ReportDefinition_INT_RANGE_HISTOGRAM:   true,
		config.ReportDefinition_NUMERIC_PERF_RAW_DUMP: true,
	},
	config.MetricDefinition_INT_HISTOGRAM: map[config.ReportDefinition_ReportType]bool{
		config.ReportDefinition_INT_RANGE_HISTOGRAM: true,
	},
	config.MetricDefinition_STRING_USED: map[config.ReportDefinition_ReportType]bool{
		config.ReportDefinition_HIGH_FREQUENCY_STRING_COUNTS: true,
		config.ReportDefinition_STRING_COUNTS_WITH_THRESHOLD: true,
	},
	config.MetricDefinition_CUSTOM: map[config.ReportDefinition_ReportType]bool{
		config.ReportDefinition_CUSTOM_RAW_DUMP: true,
	},
}

func metricReportTypePairValid(mt config.MetricDefinition_MetricType, rt config.ReportDefinition_ReportType) error {
	rts, ok := allowedReportTypes[mt]
	if !ok {
		return fmt.Errorf("Unknown metric type %s.", mt)
	}

	if _, ok = rts[rt]; !ok {
		return fmt.Errorf("Reports of type %s cannot be used with metrics of type %s", rt, mt)
	}

	return nil
}
