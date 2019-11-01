// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

package config_validator

import (
	"config"
	"config_parser"
	"testing"
)

// makeValidReport returns a valid instance of config.ReportDefinition which
// can be modified to fail various validation checks for testing purposes.
func makeValidReport() config.ReportDefinition {
	return makeValidReportWithName("the_report_name")
}

func makeValidReportWithName(name string) config.ReportDefinition {
	return config.ReportDefinition{
		Id:         config_parser.IdFromName(name),
		ReportName: name,
		ReportType: config.ReportDefinition_EVENT_COMPONENT_OCCURRENCE_COUNT,
	}
}

// Test that makeValidReport returns a valid report.
func TestValidateMakeValidReport(t *testing.T) {
	r := makeValidReport()
	if err := validateReportDefinition(r); err != nil {
		t.Errorf("Rejected valid report: %v", err)
	}
}

func TestValidateCorrectReportId(t *testing.T) {
	r := makeValidReport()
	r.Id += 1

	if err := validateReportDefinition(r); err == nil {
		t.Error("Accepted report with wrong report id.")
	}
}

func TestValidateInvalidName(t *testing.T) {
	r := makeValidReportWithName("_invalid_name")

	if err := validateReportDefinition(r); err == nil {
		t.Error("Accepted report with invalid name.")
	}
}

func TestValidateZeroReportId(t *testing.T) {
	r := makeValidReportWithName("NRaMinLNcqiYmgEypLLVGnXymNpxJzqabtbbjLycCMEohvVzZtAYpah")

	if err := validateReportDefinition(r); err == nil {
		t.Error("Accepted report with 0 id.")
	}
}

func TestValidateUnsetReportType(t *testing.T) {
	if err := validateReportType(config.MetricDefinition_EVENT_OCCURRED, config.ReportDefinition_REPORT_TYPE_UNSET); err == nil {
		t.Error("Accepted report with no report type set.")
	}
}

// Test that validateLocalPrivacyNoiseLevel accepts a ReportDefinition if and only if it has a local_privacy_noise_level field.
func TestValidateLocalPrivacyNoiseLevel(t *testing.T) {
	r := makeValidReport()

	if err := validateLocalPrivacyNoiseLevel(r); err == nil {
		t.Error("Accepted report definition with local_privacy_noise_level unset.")
	}

	r.LocalPrivacyNoiseLevel = config.ReportDefinition_SMALL
	if err := validateLocalPrivacyNoiseLevel(r); err != nil {
		t.Errorf("Rejected report definition with local_privacy_noise_level set: %v", err)
	}
}

// Test that validateWindowSizeAndAggregationWindow rejects a ReportDefinition with neither a window_size nor an aggregation_window
// field, a ReportDefinition with both fields, and a ReportDefinition where either field contains an UNSET window.
func TestValidateWindowSizeAndAggregationWindow(t *testing.T) {
	kSevenDayWindow := &config.OnDeviceAggregationWindow{
		Units: &config.OnDeviceAggregationWindow_Days{Days: config.AggregationDays_DAYS_7},
	}
	kOneHourWindow := &config.OnDeviceAggregationWindow{
		Units: &config.OnDeviceAggregationWindow_Hours{Hours: config.AggregationHours_HOURS_1},
	}
	kUnsetHourWindow := &config.OnDeviceAggregationWindow{
		Units: &config.OnDeviceAggregationWindow_Hours{Hours: config.AggregationHours_HOURS_UNSET},
	}

	r := makeValidReport()

	if err := validateWindowSizeAndAggregationWindow(r); err == nil {
		t.Error("Accepted report definition without window_size or aggregation_window field.")
	}

	r.WindowSize = []config.WindowSize{config.WindowSize_WINDOW_1_DAY, config.WindowSize_UNSET}
	if err := validateWindowSizeAndAggregationWindow(r); err == nil {
		t.Error("Accepted report definition with an UNSET window size.")
	}

	r.WindowSize = []config.WindowSize{}
	r.AggregationWindow = []*config.OnDeviceAggregationWindow{kSevenDayWindow, kUnsetHourWindow}
	if err := validateWindowSizeAndAggregationWindow(r); err == nil {
		t.Error("Accepted report definition with an UNSET aggregation window.")
	}

	r.WindowSize = []config.WindowSize{config.WindowSize_WINDOW_1_DAY, config.WindowSize_WINDOW_7_DAYS}
	r.AggregationWindow = []*config.OnDeviceAggregationWindow{kSevenDayWindow, kOneHourWindow}
	if err := validateWindowSizeAndAggregationWindow(r); err == nil {
		t.Error("Accepted report definition with both a window_size and an aggregation_window.")
	}

	r.WindowSize = []config.WindowSize{}
	r.AggregationWindow = []*config.OnDeviceAggregationWindow{kSevenDayWindow, kOneHourWindow}
	if err := validateWindowSizeAndAggregationWindow(r); err != nil {
		t.Errorf("Rejected report definition with valid aggregation window: %v", err)
	}

	r.WindowSize = []config.WindowSize{config.WindowSize_WINDOW_1_DAY, config.WindowSize_WINDOW_7_DAYS}
	r.AggregationWindow = []*config.OnDeviceAggregationWindow{}
	if err := validateWindowSizeAndAggregationWindow(r); err != nil {
		t.Errorf("Rejected report definition with valid window_size field: %v", err)
	}
}

// Test that local_privacy_noise_level must be set if the report type is SIMPLE_OCCURRENCE_COUNT.
func TestValidateReportDefinitionForSimpleOccurrenceCount(t *testing.T) {
	r := makeValidReport()
	r.ReportType = config.ReportDefinition_SIMPLE_OCCURRENCE_COUNT

	if err := validateReportDefinition(r); err == nil {
		t.Error("Accepted report definition of type SIMPLE_OCCURRENCE_COUNT with local_privacy_noise_level unset.")
	}
}

// Test that local_privacy_noise_level must be set if the report type is HIGH_FREQUENCY_STRING_COUNTS.
func TestValidateReportDefinitionForHighFrequencyStringCounts(t *testing.T) {
	r := makeValidReport()
	r.ReportType = config.ReportDefinition_HIGH_FREQUENCY_STRING_COUNTS

	if err := validateReportDefinition(r); err == nil {
		t.Error("Accepted report definition of type HIGH_FREQUENCY_STRING_COUNTS with local_privacy_noise_level unset.")
	}
}

// Test that local_privacy_noise_level, and exactly one of window_size or aggregation_window, must be set if the report type is UNIQUE_N_DAY_ACTIVES.
func TestValidateReportDefinitionForUniqueActives(t *testing.T) {
	kSevenDayWindow := &config.OnDeviceAggregationWindow{
		Units: &config.OnDeviceAggregationWindow_Days{Days: config.AggregationDays_DAYS_7},
	}
	kUnsetHourWindow := &config.OnDeviceAggregationWindow{
		Units: &config.OnDeviceAggregationWindow_Hours{Hours: config.AggregationHours_HOURS_UNSET},
	}

	r := makeValidReport()
	r.ReportType = config.ReportDefinition_UNIQUE_N_DAY_ACTIVES

	// Add a valid aggregation_window, but not a local_privacy_noise_level.
	r.AggregationWindow = []*config.OnDeviceAggregationWindow{kSevenDayWindow}
	if err := validateReportDefinition(r); err == nil {
		t.Error("Accepted report definition of type UNIQUE_N_DAY_ACTIVES with local_privacy_noise_level unset.")
	}

	// Remove aggregation_window and add a local_privacy_noise_level.
	r.AggregationWindow = []*config.OnDeviceAggregationWindow{}
	r.LocalPrivacyNoiseLevel = config.ReportDefinition_SMALL
	if err := validateReportDefinition(r); err == nil {
		t.Error("Accepted report definition of type UNIQUE_N_DAY_ACTIVES without window_size or aggregation_window field.")
	}

	// Add a valid aggregation_window, but also add an UNSET aggregation_window.
	r.AggregationWindow = []*config.OnDeviceAggregationWindow{kSevenDayWindow, kUnsetHourWindow}
	if err := validateReportDefinition(r); err == nil {
		t.Error("Accepted report definition of type UNIQUE_N_DAY_ACTIVES with window_size field containing an UNSET window size.")
	}

	// Remove the UNSET aggregation_window and add a valid window_size.
	r.WindowSize = []config.WindowSize{config.WindowSize_WINDOW_1_DAY}
	r.AggregationWindow = []*config.OnDeviceAggregationWindow{kSevenDayWindow}
	if err := validateReportDefinition(r); err == nil {
		t.Errorf("Accepted report definition of type UNIQUE_N_DAY_ACTIVES with both window_size and aggregation_window fields.")
	}

	// A report with a valid window_size and no aggregation_window should be accepted.
	r.WindowSize = []config.WindowSize{config.WindowSize_WINDOW_1_DAY}
	r.AggregationWindow = []*config.OnDeviceAggregationWindow{}
	if err := validateReportDefinition(r); err != nil {
		t.Errorf("Rejected report definition of type UNIQUE_N_DAY_ACTIVES with valid window_size and no aggregation_window.")
	}

	// A report with a valid aggregation_window and no window_size should be accepted.
	r.WindowSize = []config.WindowSize{}
	r.AggregationWindow = []*config.OnDeviceAggregationWindow{kSevenDayWindow}
	if err := validateReportDefinition(r); err != nil {
		t.Errorf("Rejected report definition of type UNIQUE_N_DAY_ACTIVES with valid aggregation_window and no window_size.")
	}
}

// Test that exactly one of window_size or aggregation_window must be set if the report type is PER_DEVICE_NUMERIC_STATS.
func TestValidateReportDefinitionForPerDeviceNumericStats(t *testing.T) {
	kSevenDayWindow := &config.OnDeviceAggregationWindow{
		Units: &config.OnDeviceAggregationWindow_Days{Days: config.AggregationDays_DAYS_7},
	}
	kUnsetHourWindow := &config.OnDeviceAggregationWindow{
		Units: &config.OnDeviceAggregationWindow_Hours{Hours: config.AggregationHours_HOURS_UNSET},
	}

	r := makeValidReport()
	r.ReportType = config.ReportDefinition_PER_DEVICE_NUMERIC_STATS

	if err := validateReportDefinition(r); err == nil {
		t.Error("Accepted report definition of type PER_DEVICE_NUMERIC_STATS without window_size or aggregation_window field.")
	}

	// Add a valid window to aggregation_window but also add an UNSET aggregation window.
	r.AggregationWindow = []*config.OnDeviceAggregationWindow{kSevenDayWindow, kUnsetHourWindow}
	if err := validateReportDefinition(r); err == nil {
		t.Error("Accepted report definition of type PER_DEVICE_NUMERIC_STATS with aggregation_window field containing an UNSET aggregation window.")
	}

	// Remove the UNSET aggregation_window and add a valid window_size.
	r.WindowSize = []config.WindowSize{config.WindowSize_WINDOW_1_DAY}
	r.AggregationWindow = []*config.OnDeviceAggregationWindow{kSevenDayWindow}
	if err := validateReportDefinition(r); err == nil {
		t.Errorf("Accepted report definition of type PER_DEVICE_NUMERIC_STATS with both window_size and aggregation_window fields")
	}

	// A report with a valid window_size and no aggregation_window should be accepted.
	r.WindowSize = []config.WindowSize{config.WindowSize_WINDOW_1_DAY}
	r.AggregationWindow = []*config.OnDeviceAggregationWindow{}
	if err := validateReportDefinition(r); err != nil {
		t.Errorf("Rejected report definition of type PER_DEVICE_NUMERIC_STATS with valid window_size and no aggregation_window.")
	}

	// A report with a valid aggregation_window and no window_size should be accepted.
	r.WindowSize = []config.WindowSize{}
	r.AggregationWindow = []*config.OnDeviceAggregationWindow{kSevenDayWindow}
	if err := validateReportDefinition(r); err != nil {
		t.Errorf("Rejected report definition of type PER_DEVICE_NUMERIC_STATS with valid aggregation_window and no window_size.")
	}
}

// Test that exactly one of window_size or aggregation_window must be set if the report type is PER_DEVICE_HISTOGRAM.
func TestValidateReportDefinitionForPerDeviceHistogram(t *testing.T) {
	kSevenDayWindow := &config.OnDeviceAggregationWindow{
		Units: &config.OnDeviceAggregationWindow_Days{Days: config.AggregationDays_DAYS_7},
	}
	kUnsetHourWindow := &config.OnDeviceAggregationWindow{
		Units: &config.OnDeviceAggregationWindow_Hours{Hours: config.AggregationHours_HOURS_UNSET},
	}

	r := makeValidReport()
	r.ReportType = config.ReportDefinition_PER_DEVICE_HISTOGRAM

	if err := validateReportDefinition(r); err == nil {
		t.Error("No int_buckets specified for report of type PER_DEVICE_HISTOGRAM.")
	}

	r.IntBuckets = &config.IntegerBuckets{}
	if err := validateReportDefinition(r); err == nil {
		t.Error("Accepted report definition of type PER_DEVICE_HISTOGRAM without window_size field.")
	}

	// Add a valid window to aggregation_window but also add an UNSET aggregation window.
	r.AggregationWindow = []*config.OnDeviceAggregationWindow{kSevenDayWindow, kUnsetHourWindow}
	if err := validateReportDefinition(r); err == nil {
		t.Error("Accepted report definition of type PER_DEVICE_HISTOGRAM with aggregation_window field containing an UNSET aggregation window.")
	}

	// Remove the UNSET aggregation_window and add a valid window_size.
	r.WindowSize = []config.WindowSize{config.WindowSize_WINDOW_1_DAY}
	r.AggregationWindow = []*config.OnDeviceAggregationWindow{kSevenDayWindow}
	if err := validateReportDefinition(r); err == nil {
		t.Errorf("Accepted report definition of type PER_DEVICE_HISTOGRAM with both window_size and aggregation_window fields")
	}

	// A report with a valid window_size and no aggregation_window should be accepted.
	r.WindowSize = []config.WindowSize{config.WindowSize_WINDOW_1_DAY}
	r.AggregationWindow = []*config.OnDeviceAggregationWindow{}
	if err := validateReportDefinition(r); err != nil {
		t.Errorf("Rejected report definition of type PER_DEVICE_HISTOGRAM with valid window_size and no aggregation_window.")
	}

	// A report with a valid aggregation_window and no window_size should be accepted.
	r.WindowSize = []config.WindowSize{}
	r.AggregationWindow = []*config.OnDeviceAggregationWindow{kSevenDayWindow}
	if err := validateReportDefinition(r); err != nil {
		t.Errorf("Rejected report definition of type PER_DEVICE_HISTOGRAM with valid aggregation_window and no window_size.")
	}
}

// Test percentiles range for NUMERIC_AGGREGATION report types.
func TestValidateReportDefinitionForNumericAggregation(t *testing.T) {
	r := makeValidReport()
	r.ReportType = config.ReportDefinition_NUMERIC_AGGREGATION

	// Test that percentiles are optional.
	if err := validateReportDefinition(r); err != nil {
		t.Error("Rejected report definition of type NUMERIC_AGGREGATION with no percentiles set.")
	}

	// Test that percentiles between 0 and 100 are accepted.
	r.Percentiles = []uint32{0, 25, 50, 75, 90, 99, 100}
	if err := validateReportDefinition(r); err != nil {
		t.Error("Rejected report definition of type NUMERIC_AGGREGATION with valid percentiles.")
	}

	// Test that out of bounds percentiles are rejected.
	r.Percentiles = []uint32{0, 25, 50, 75, 100, 101}
	if err := validateReportDefinition(r); err == nil {
		t.Error("Accepted report definition of type NUMERIC_AGGREGATION with invalid percentiles.")
	}
}
