// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

package config_parser

import (
	"config"
	"testing"
)

func TestParsePrivacyEncodingRecord(t *testing.T) {
	var tests = []struct {
		input          []string
		valid          bool
		expectedKey    privacyEncodingParamsKey
		expectedParams privacyEncodingParams
	}{
		// Valid records:
		{[]string{"1.0", "160000", "1", "0.00022002216428518295", "19"}, true, privacyEncodingParamsKey{1.0, 160000, 1}, privacyEncodingParams{0.00022002216428518295, 19}},
		{[]string{"1.0", "2560000", "1", "1.821480691432953e-05", "44"}, true, privacyEncodingParamsKey{1.0, 2560000, 1}, privacyEncodingParams{1.821480691432953e-05, 44}},

		// Invalid records:
		// Wrong number of columns.
		{[]string{"1.0", "2560000", "1", "1.821480691432953e-05"}, false, privacyEncodingParamsKey{}, privacyEncodingParams{}},
		{[]string{"1.0", "2560000", "1", "1.821480691432953e-05", "44", "42"}, false, privacyEncodingParamsKey{}, privacyEncodingParams{}},
		// Unparseable entry.
		{[]string{"1.0", "2560000.1234", "1", "1.821480691432953e-05", "44"}, false, privacyEncodingParamsKey{}, privacyEncodingParams{}},
	}
	for _, test := range tests {
		key, params, err := parsePrivacyEncodingRecord(test.input)
		if test.valid && err != nil {
			t.Errorf("parsePrivacyEncodingRecord(%v) failed: %v", test.input, err)
		} else if !test.valid && err == nil {
			t.Errorf("parsePrivacyEncodingRecord accepted invalid input: %v", test.input)
		} else if test.valid && (key != test.expectedKey || params != test.expectedParams) {
			t.Errorf("parsePrivacyEncodingRecord(%v): expected (%v, %v), got (%v, %v)", test.input, test.expectedKey, test.expectedParams, key, params)
		}
	}
}

func TestStorePrivacyEncodingParams(t *testing.T) {
	records := [][]string{
		{"1.0", "10000", "1", "0.0024182694032788277", "9"},
		{"1.0", "20000", "1", "0.0013450710102915764", "10"},
		{"1.0", "10000", "2", "0.004249398596584797", "7"},
		{"1.0", "20000", "2", "0.002368534915149212", "9"},
		{"1.0", "10000", "10", "0.019537480548024178", "4"},
		{"1.0", "20000", "10", "0.011127800680696964", "5"},
		{"5.0", "10000", "1", "0.000906200148165226", "12"},
		{"5.0", "20000", "1", "0.000491277314722538", "15"},
		{"5.0", "10000", "2", "0.0009743086993694305", "12"},
		{"5.0", "20000", "2", "0.0005256505683064461", "14"},
		{"5.0", "10000", "10", "0.0014028092846274376", "10"},
		{"5.0", "20000", "10", "0.0007524723187088966", "13"},
	}
	constants := privacyConstants{map[config.ReportDefinition_PrivacyLevel]float64{
		config.ReportDefinition_LOW_PRIVACY:    10.0,
		config.ReportDefinition_MEDIUM_PRIVACY: 5.0,
		config.ReportDefinition_HIGH_PRIVACY:   1.0,
	}, 15000}

	r := newPrivacyEncodingParamsReader(constants)

	err := r.storePrivacyEncodingParams(records)
	if err != nil {
		t.Errorf("Failed to read records from list.")
	}

	// Check that the lookup table has the expected size.
	if len(r.paramMap) != len(records) {
		t.Errorf("Expected %v elements in lookup table, found %v", len(records), len(r.paramMap))
	}

	// Check that the lists of mapped values have the expected sizes.
	if len(r.mapped.epsilons) != 2 {
		t.Errorf("Expected 2 mapped epsilon values, found %v", len(r.mapped.epsilons))
	}
	if len(r.mapped.populations) != 2 {
		t.Errorf("Expected 2 mapped population values, found %v", len(r.mapped.populations))
	}
	if len(r.mapped.sparsities) != 3 {
		t.Errorf("Expected 2 mapped sparsity values, found %v", len(r.mapped.sparsities))
	}
}

func TestGetSparsityForReport(t *testing.T) {
	var eventCodeBufferMax uint32 = 5

	metric := config.MetricDefinition{
		EventCodeBufferMax: eventCodeBufferMax,
	}

	atLeastOnceUniqueDeviceCountsReport := config.ReportDefinition{
		ReportName:                "AtLeastOnceUniqueDeviceCounts",
		ReportType:                config.ReportDefinition_UNIQUE_DEVICE_COUNTS,
		LocalAggregationProcedure: config.ReportDefinition_AT_LEAST_ONCE,
	}
	selectFirstUniqueDeviceCountsReport := config.ReportDefinition{
		ReportName:                "SelectFirstUniqueDeviceCounts",
		ReportType:                config.ReportDefinition_UNIQUE_DEVICE_COUNTS,
		LocalAggregationProcedure: config.ReportDefinition_SELECT_FIRST,
	}
	selectMostCommonUniqueDeviceCountsReport := config.ReportDefinition{
		ReportName:                "SelectMostCommonUniqueDeviceCounts",
		ReportType:                config.ReportDefinition_UNIQUE_DEVICE_COUNTS,
		LocalAggregationProcedure: config.ReportDefinition_SELECT_MOST_COMMON,
	}
	unsupportedReport := config.ReportDefinition{
		ReportName: "FleetwideMeans",
		ReportType: config.ReportDefinition_FLEETWIDE_MEANS,
	}
	type args struct {
		metric *config.MetricDefinition
		report *config.ReportDefinition
	}
	var tests = []struct {
		input    args
		valid    bool
		expected uint64
	}{
		// Valid input:
		{args{&metric, &atLeastOnceUniqueDeviceCountsReport}, true, uint64(eventCodeBufferMax)},
		{args{&metric, &selectFirstUniqueDeviceCountsReport}, true, 1},
		{args{&metric, &selectMostCommonUniqueDeviceCountsReport}, true, 1},

		// Invalid input:
		// This report type is not supported yet.
		{args{&metric, &unsupportedReport}, false, 0},
	}
	for _, test := range tests {
		result, err := getSparsityForReport(test.input.metric, test.input.report)
		if test.valid && err != nil {
			t.Errorf("getSparsityForReport() failed for report %v: %v", test.input.report.ReportName, err)
		} else if !test.valid && err == nil {
			t.Errorf("getSparsityForReport() accepted invalid report: %v", test.input.report.ReportName)
		} else if test.valid && result != test.expected {
			t.Errorf("getSparsityForReport() for report %v: expected %v, got %v", test.input.report.ReportName, test.expected, result)
		}
	}
}

func TestFindFloat64Leq(t *testing.T) {
	type args struct {
		x    float64
		vals []float64
	}
	var tests = []struct {
		input    args
		valid    bool
		expected float64
	}{
		// Valid input:
		{args{1.0, []float64{1.0, 5.0, 10.0}}, true, 1.0},
		{args{2.0, []float64{1.0, 5.0, 10.0}}, true, 1.0},
		{args{10.0, []float64{1.0, 5.0, 10.0}}, true, 10.0},
		{args{11.0, []float64{1.0, 5.0, 10.0}}, true, 10.0},

		// Invalid input:
		// |x| is smaller than all elements of |vals|.
		{args{0.5, []float64{1.0, 5.0, 10.0}}, false, 0.0},
		// |vals| is empty.
		{args{1.0, []float64{}}, false, 0.0},
	}
	for _, test := range tests {
		result, err := findFloat64Leq(test.input.x, test.input.vals)
		if test.valid && err != nil {
			t.Errorf("findFloat64Leq(%v) failed: %v", test.input, err)
		} else if !test.valid && err == nil {
			t.Errorf("findFloat64Leq accepted invalid input: %v", test.input)
		} else if test.valid && result != test.expected {
			t.Errorf("findFloat64(%v): expected %v, got %v", test.input, test.expected, result)
		}
	}
}

func TestFindUint64Leq(t *testing.T) {
	type args struct {
		x    uint64
		vals []uint64
	}
	var tests = []struct {
		input    args
		valid    bool
		expected uint64
	}{
		// Valid input:
		{args{1, []uint64{1, 5, 10}}, true, 1},
		{args{2, []uint64{1, 5, 10}}, true, 1},
		{args{10, []uint64{1, 5, 10}}, true, 10},
		{args{11, []uint64{1, 5, 10}}, true, 10},

		// Invalid input:
		// |x| is smaller than all elements of |vals|.
		{args{0, []uint64{1, 5, 10}}, false, 0},
		// |vals| is empty.
		{args{10000, []uint64{}}, false, 0},
	}
	for _, test := range tests {
		result, err := findUint64Leq(test.input.x, test.input.vals)
		if test.valid && err != nil {
			t.Errorf("findUint64Leq(%v) failed: %v", test.input, err)
		} else if !test.valid && err == nil {
			t.Errorf("findUint64Leq accepted invalid input: %v", test.input)
		} else if test.valid && result != test.expected {
			t.Errorf("findUint64Leq(%v): expected %v, got %v", test.input, test.expected, result)
		}
	}
}

func TestFindUint64Geq(t *testing.T) {
	type args struct {
		x    uint64
		vals []uint64
	}
	var tests = []struct {
		input    args
		valid    bool
		expected uint64
	}{
		// Valid input:
		{args{0, []uint64{1, 5, 10}}, true, 1},
		{args{1, []uint64{1, 5, 10}}, true, 1},
		{args{2, []uint64{1, 5, 10}}, true, 5},
		{args{10, []uint64{1, 5, 10}}, true, 10},

		// Invalid input:
		// |x| is larger than all elements of |vals|.
		{args{11, []uint64{1, 5, 10}}, false, 0},
		// |vals| is empty.
		{args{1, []uint64{}}, false, 0},
	}
	for _, test := range tests {
		result, err := findUint64Geq(test.input.x, test.input.vals)
		if test.valid && err != nil {
			t.Errorf("findUint64Geq(%v) failed: %v", test.input, err)
		} else if !test.valid && err == nil {
			t.Errorf("findUint64Geq accepted invalid input: %v", test.input)
		} else if test.valid && result != test.expected {
			t.Errorf("findUint64Geq(%v): expected %v, got %v", test.input, test.expected, result)
		}
	}
}

func TestGetBestMappedKey(t *testing.T) {
	type args struct {
		epsilon    float64
		population uint64
		sparsity   uint64
		mapped     *paramKeyComponents
	}
	var vals = paramKeyComponents{[]float64{1.0, 5.0, 10.0}, []uint64{10000, 20000, 40000, 80000}, []uint64{1, 2, 3, 4, 5, 10}}
	var tests = []struct {
		input    args
		valid    bool
		expected privacyEncodingParamsKey
	}{
		// Valid args:
		// All args are present in a mapped key.
		{args{1.0, 10000, 1, &vals}, true, privacyEncodingParamsKey{1.0, 10000, 1}},
		{args{5.0, 40000, 3, &vals}, true, privacyEncodingParamsKey{5.0, 40000, 3}},
		{args{10.0, 80000, 10, &vals}, true, privacyEncodingParamsKey{10.0, 80000, 10}},
		// Some arg is not present in a mapped key, but the input is valid.
		{args{2.0, 48000, 6, &vals}, true, privacyEncodingParamsKey{1.0, 40000, 10}},
		{args{6.0, 60000, 9, &vals}, true, privacyEncodingParamsKey{5.0, 40000, 10}},
		{args{12.0, 80001, 1, &vals}, true, privacyEncodingParamsKey{10.0, 80000, 1}},

		// Invalid args:
		// Epsilon is too small.
		{args{0.5, 40000, 10, &vals}, false, privacyEncodingParamsKey{}},
		// Population is too small.
		{args{6.0, 5000, 10, &vals}, false, privacyEncodingParamsKey{}},
		// Sparsity is too large.
		{args{6.0, 40000, 11, &vals}, false, privacyEncodingParamsKey{}},
	}
	for _, test := range tests {
		result, err := getBestMappedKey(test.input.epsilon, test.input.population, test.input.sparsity, test.input.mapped)
		if test.valid && err != nil {
			t.Errorf("getBestMappedKey(%v) failed: %v", test.input, err)
		} else if !test.valid && err == nil {
			t.Errorf("getBestMappedKey accepted invalid input: %v", test.input)
		} else if test.valid && result != test.expected {
			t.Errorf("getBestMappedKey(%v): expected %v, got %v", test.input, test.expected, result)
		}
	}
}

func TestGetPrivacyEncodingParams(t *testing.T) {
	records := [][]string{
		{"1.0", "10000", "1", "0.0024182694032788277", "9"},
		{"1.0", "20000", "1", "0.0013450710102915764", "10"},
		{"1.0", "10000", "2", "0.004249398596584797", "7"},
		{"1.0", "20000", "2", "0.002368534915149212", "9"},
		{"1.0", "10000", "10", "0.019537480548024178", "4"},
		{"1.0", "20000", "10", "0.011127800680696964", "5"},
		{"5.0", "10000", "1", "0.000906200148165226", "12"},
		{"5.0", "20000", "1", "0.000491277314722538", "15"},
		{"5.0", "10000", "2", "0.0009743086993694305", "12"},
		{"5.0", "20000", "2", "0.0005256505683064461", "14"},
		{"5.0", "10000", "10", "0.0014028092846274376", "10"},
		{"5.0", "20000", "10", "0.0007524723187088966", "13"},
	}
	constants := privacyConstants{map[config.ReportDefinition_PrivacyLevel]float64{
		config.ReportDefinition_LOW_PRIVACY:    10.0,
		config.ReportDefinition_MEDIUM_PRIVACY: 5.0,
		config.ReportDefinition_HIGH_PRIVACY:   1.0,
	}, 15000}

	r := newPrivacyEncodingParamsReader(constants)

	err := r.storePrivacyEncodingParams(records)
	if err != nil {
		t.Errorf("Failed precondition: failed to read records from list.")
	}

	metric := config.MetricDefinition{
		EventCodeBufferMax: 5,
	}

	highPrivacyAtLeastOnceReport := config.ReportDefinition{
		ReportName:                "HighPrivacyAtLeastOnceReport",
		ReportType:                config.ReportDefinition_UNIQUE_DEVICE_COUNTS,
		PrivacyLevel:              config.ReportDefinition_HIGH_PRIVACY,
		LocalAggregationProcedure: config.ReportDefinition_AT_LEAST_ONCE,
	}
	lowPrivacySelectFirstReport := config.ReportDefinition{
		ReportName:                "LowPrivacySelectFirstReport",
		ReportType:                config.ReportDefinition_UNIQUE_DEVICE_COUNTS,
		PrivacyLevel:              config.ReportDefinition_LOW_PRIVACY,
		LocalAggregationProcedure: config.ReportDefinition_SELECT_FIRST,
	}
	unsupportedReport := config.ReportDefinition{
		ReportName: "UnsupportedReport",
		ReportType: config.ReportDefinition_FLEETWIDE_MEANS,
	}

	type args struct {
		metric *config.MetricDefinition
		report *config.ReportDefinition
	}
	var tests = []struct {
		input    args
		valid    bool
		expected privacyEncodingParams
	}{
		// Valid input:
		// The target epsilon is 1.0 and the sparsity is metric.EventCodeBufferMax. The best-match key is {1.0, 10000, 10}.
		{args{&metric, &highPrivacyAtLeastOnceReport}, true, privacyEncodingParams{0.019537480548024178, 4}},
		// The target epsilon is 10.0 and the sparsity is 1. The best-match key is {5.0, 10000, 1}.
		{args{&metric, &lowPrivacySelectFirstReport}, true, privacyEncodingParams{0.000906200148165226, 12}},

		// Invalid input:
		// This report type is not supported yet.
		{args{&metric, &unsupportedReport}, false, privacyEncodingParams{}},
	}
	for _, test := range tests {
		result, err := r.getPrivacyEncodingParams(test.input.metric, test.input.report)
		if test.valid && err != nil {
			t.Errorf("getPrivacyEncodingParams() failed for report %v: %v", test.input.report.ReportName, err)
		} else if !test.valid && err == nil {
			t.Errorf("getPrivacyEncodingParams() accepted invalid report: %v", test.input.report.ReportName)
		} else if test.valid && result != test.expected {
			t.Errorf("getPrivacyEncodingParams() for report %v: expected %v, got %v", test.input.report.ReportName, test.expected, result)
		}
	}
}
