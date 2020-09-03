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
	privacyCalculator, err := newPrivacyEncodingParamsCalculatorFromRecords(testConstants, testRecords)
	if err != nil {
		t.Fatal("Failed to create PrivacyEncodingParamsCalculator")
	}
	errorCalculator := ErrorCalculator{
		calc: *privacyCalculator,
	}

	uniqueDeviceCounts := config.ReportDefinition{
		ReportName:                "UniqueDeviceCounts",
		ReportType:                config.ReportDefinition_UNIQUE_DEVICE_COUNTS,
		LocalAggregationProcedure: config.ReportDefinition_AT_LEAST_ONCE,
	}
	unsupportedReport := config.ReportDefinition{
		ReportName: "FleetwideMeans",
		ReportType: config.ReportDefinition_FLEETWIDE_MEANS,
	}
	lowPrivacyReport := config.ReportDefinition{
		ReportName:                "UniqueDeviceCounts_LowPrivacy",
		ReportType:                config.ReportDefinition_UNIQUE_DEVICE_COUNTS,
		LocalAggregationProcedure: config.ReportDefinition_AT_LEAST_ONCE,
		PrivacyLevel:              config.ReportDefinition_LOW_PRIVACY,
	}
	mediumPrivacyReport := config.ReportDefinition{
		ReportName:                "UniqueDeviceCounts_MediumPrivacy",
		ReportType:                config.ReportDefinition_UNIQUE_DEVICE_COUNTS,
		LocalAggregationProcedure: config.ReportDefinition_AT_LEAST_ONCE,
		PrivacyLevel:              config.ReportDefinition_MEDIUM_PRIVACY,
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
		{args{&metric, &uniqueDeviceCounts, ErrorEstimationParams{epsilon: 1}}, true, 0.027630169965616323},
		{args{&metric, &uniqueDeviceCounts, ErrorEstimationParams{epsilon: 5}}, true, 0.0019838719157430217},
		{args{&metric, &uniqueDeviceCounts, ErrorEstimationParams{epsilon: 10}}, true, 0.0019838719157430217},

		{args{&metric, &highPrivacyReport, ErrorEstimationParams{population: 100000}}, true, 45.54705144402071},
		{args{&metric, &highPrivacyReport, ErrorEstimationParams{population: 1000000}}, true, 144.03242326796658},
		{args{&metric, &highPrivacyReport, ErrorEstimationParams{epsilon: 5, population: 1000000}}, true, 37.53311962015433},

		{args{&metric, &lowPrivacyReport, ErrorEstimationParams{}}, true, 0.0019838719157430217},
		{args{&metric, &mediumPrivacyReport, ErrorEstimationParams{}}, true, 0.0019838719157430217},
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
