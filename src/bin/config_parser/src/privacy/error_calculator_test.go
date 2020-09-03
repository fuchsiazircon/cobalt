// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

package privacy

import (
	"config"
	"testing"

	"github.com/golang/glog"
)

// The try-bots expect glog to be imported, but we do not use it.
var _ = glog.Info

var metric = config.MetricDefinition{
	EventCodeBufferMax: 5,
}

func TestEstimateWithEpsilon(t *testing.T) {
	privacyParamsCalculator, err := newPrivacyEncodingParamsCalculatorFromRecords(testEpsilonRecords, testPopulationRecords, testParamRecords)
	if err != nil {
		t.Fatal("Failed to create PrivacyEncodingParamsCalculator")
	}
	errorCalculator := NewErrorCalculator(*privacyParamsCalculator)

	uniqueDeviceCounts := config.ReportDefinition{
		ReportName:                "UniqueDeviceCounts",
		ReportType:                config.ReportDefinition_UNIQUE_DEVICE_COUNTS,
		LocalAggregationProcedure: config.ReportDefinition_SELECT_FIRST,
	}
	unsupportedReport := config.ReportDefinition{
		ReportName: "FleetwideMeans",
		ReportType: config.ReportDefinition_FLEETWIDE_MEANS,
	}
	lowPrivacyReport := config.ReportDefinition{
		ReportName:                "UniqueDeviceCounts_LowPrivacy",
		ReportType:                config.ReportDefinition_UNIQUE_DEVICE_COUNTS,
		LocalAggregationProcedure: config.ReportDefinition_SELECT_FIRST,
		PrivacyLevel:              config.ReportDefinition_LOW_PRIVACY,
	}
	highPrivacyReport := config.ReportDefinition{
		ReportName:                "UniqueDeviceCounts_HighPrivacy",
		ReportType:                config.ReportDefinition_UNIQUE_DEVICE_COUNTS,
		LocalAggregationProcedure: config.ReportDefinition_AT_LEAST_ONCE,
		PrivacyLevel:              config.ReportDefinition_HIGH_PRIVACY,
	}

	type args struct {
		metric *config.MetricDefinition
		report *config.ReportDefinition
		params ErrorEstimationParams
	}
	var tests = []struct {
		input    args
		valid    bool
		expected float64
	}{
		// Override epsilon value.
		{args{&metric, &uniqueDeviceCounts, ErrorEstimationParams{epsilon: 1}}, true, 0.00341994938758881},
		{args{&metric, &uniqueDeviceCounts, ErrorEstimationParams{epsilon: 10}}, true, 0.001281560539759771},

		// Override population estimate.
		{args{&metric, &highPrivacyReport, ErrorEstimationParams{population: 100000}}, true, 33.92730915051805},
		{args{&metric, &highPrivacyReport, ErrorEstimationParams{population: 1000000}}, true, 107.28757179630948},

		// Override epsilon and population.
		{args{&metric, &highPrivacyReport, ErrorEstimationParams{epsilon: 10, population: 1000000}}, true, 27.46223547692706},

		// If no privacy is set, use the report's PrivacyLevel.
		{args{&metric, &lowPrivacyReport, ErrorEstimationParams{}}, true, 0.001281560539759771},
		{args{&metric, &highPrivacyReport, ErrorEstimationParams{}}, true, 0.027630169965616323},

		// Invalid input:
		// This report type is not currently supported.
		{args{&metric, &unsupportedReport, ErrorEstimationParams{}}, false, 1.0},
	}

	for _, test := range tests {
		result, err := errorCalculator.Estimate(test.input.metric, test.input.report, test.input.params)
		if test.valid && err != nil {
			t.Errorf("Estimate failed for report %v: %v", test.input.report.ReportName, err)
		} else if !test.valid && err == nil {
			t.Errorf("Estimate accepted invalid report: %v", test.input.report.ReportName)
		} else if test.valid && result != test.expected {
			t.Errorf("Estimate for report %v and params %v: expected %v, got %v", test.input.report.ReportName, test.input.params, test.expected, result)
		}
	}
}
