// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

package config_parser

import (
	"config"
	"encoding/csv"
	"fmt"
	"os"
	"sort"
	"strconv"
)

// The parameters which the PrivacyEncoder needs in order to encode observations for a report.
// The config parser will copy these values into the ReportDefinition for the corresponding report.
type privacyEncodingParams struct {
	probBitFlip    float64
	numIndexPoints uint32
}

// The key used to look up the privacyEncodingParams for a given report from a precomputed table.
type privacyEncodingParamsKey struct {
	epsilon    float64
	population uint64
	sparsity   uint64
}

// Constants needed in order to map the PrivacyLevel of a report to a privacyEncodingParams.
//
// TODO(pesk, azani): decide how and where these values will be specified.
type privacyConstants struct {
	// The target shuffled epsilon corresponding to each Cobalt PrivacyLevel.
	epsilonForPrivacyLevel map[config.ReportDefinition_PrivacyLevel]float64
	// The estimated population size.
	//
	// TODO(pesk, azani): should |population| be a map from, say, customer IDs to estimated population sizes?
	population uint64
}

// A container for the sets of values which may appear in a privacyEncodingParamsKey.
// Each list should be sorted in increasing order.
type paramKeyComponents struct {
	epsilons    []float64
	populations []uint64
	sparsities  []uint64
}

// Maintains a lookup table |paramMap| mapping privacyEncodingParamsKeys to privacyEncodingParams.
type privacyEncodingParamsReader struct {
	constants privacyConstants
	// The lookup table.
	paramMap map[privacyEncodingParamsKey]privacyEncodingParams
	// The epsilon values, population sizes, and sparsities which are mapped in |paramMap|.
	// Any element of the cross product of the lists in |mapped| should be a valid key of |paramMap|.
	mapped paramKeyComponents
}

// Factory method for creating a privacyEncodingParamsReader.
func newPrivacyEncodingParamsReader(pc privacyConstants) (r *privacyEncodingParamsReader) {
	m := make(map[privacyEncodingParamsKey]privacyEncodingParams)

	return &privacyEncodingParamsReader{constants: pc, paramMap: m}
}

// Reads in records from a csv file with the following column format:
//
// {epsilon, population, sparsity, prob_bit_flip, num_index_points}
//
// For each record, forms a pair (privacyEncodingParamsKey, privacyEncodingParams) and stores it in the reader's lookup table.
func (r *privacyEncodingParamsReader) readFromFile(path string) (err error) {
	info, err := os.Stat(path)
	if err != nil {
		return err
	}

	if !info.Mode().IsRegular() {
		return fmt.Errorf("%v is not a file.", path)
	}

	f, err := os.Open(path)
	if err != nil {
		return err
	}

	file_reader := csv.NewReader(f)
	records, err := file_reader.ReadAll()
	if err != nil {
		return err
	}

	return r.storePrivacyEncodingParams(records)
}

// Parses |records| and populates the reader's |paramMap| lookup table |paramMap|.
// Also populates the reader's |mapped| field with lists of the mapped epsilons, population sizes, and sparsities,
// each sorted in increasing order.
func (r *privacyEncodingParamsReader) storePrivacyEncodingParams(records [][]string) (err error) {
	epsilons := make(map[float64]bool)
	populations := make(map[uint64]bool)
	sparsities := make(map[uint64]bool)

	for _, record := range records {
		key, params, err := parsePrivacyEncodingRecord(record)
		if err != nil {
			return err
		}
		r.paramMap[key] = params

		epsilons[key.epsilon] = true
		populations[key.population] = true
		sparsities[key.sparsity] = true
	}

	sortAndStoreKeysFloat64(epsilons, &r.mapped.epsilons)
	sortAndStoreKeysUint64(populations, &r.mapped.populations)
	sortAndStoreKeysUint64(sparsities, &r.mapped.sparsities)

	return nil
}

// Parses a record into a privacyEncodingParamsKey and a privacyEncodingParams.
func parsePrivacyEncodingRecord(record []string) (key privacyEncodingParamsKey, params privacyEncodingParams, err error) {
	if len(record) != 5 {
		return key, params, fmt.Errorf("Wrong record size: %d", len(record))
	}
	epsilon, err := strconv.ParseFloat(record[0], 64)
	if err != nil {
		return key, params, err
	}
	population, err := strconv.ParseUint(record[1], 10, 64)
	if err != nil {
		return key, params, err
	}
	sparsity, err := strconv.ParseUint(record[2], 10, 64)
	if err != nil {
		return key, params, err
	}
	probBitFlip, err := strconv.ParseFloat(record[3], 64)
	if err != nil {
		return key, params, err
	}
	numIndexPoints, err := strconv.ParseUint(record[4], 10, 32)
	if err != nil {
		return key, params, err
	}
	key.epsilon = epsilon
	key.population = population
	key.sparsity = sparsity

	params.probBitFlip = probBitFlip
	params.numIndexPoints = uint32(numIndexPoints)

	return key, params, nil
}

// Extracts the keys from |m|, sorts them in increasing order, and stores them in |vals|.
func sortAndStoreKeysFloat64(m map[float64]bool, vals *[]float64) {
	*vals = make([]float64, 0, len(m))
	for key, _ := range m {
		*vals = append(*vals, key)
	}
	sort.Float64s(*vals)
}

// Extracts the keys from |m|, sorts them in increasing order, and stores them in |vals|.
func sortAndStoreKeysUint64(m map[uint64]bool, vals *[]uint64) {
	*vals = make([]uint64, 0, len(m))
	for key, _ := range m {
		*vals = append(*vals, key)
	}
	sort.Slice(*vals, func(i, j int) bool { return (*vals)[i] < (*vals)[j] })
}

// Given a |metric| and |report|, looks up the corresponding privacyEncodingParams from |r|'s paramMap.
//
// If paramMap does not have a key which exactly matches the values drawn from |metric|, |report|, and |r.constants|,
// then parameters are returned for the closest key which provides at least as much privacy as is required by
// |report|'s PrivacyLevel. See getBestMappedKey for more details.
func (r *privacyEncodingParamsReader) getPrivacyEncodingParams(metric *config.MetricDefinition, report *config.ReportDefinition) (params privacyEncodingParams, err error) {
	epsilon, ok := r.constants.epsilonForPrivacyLevel[report.PrivacyLevel]
	if !ok {
		return params, fmt.Errorf("No epsilon found for privacy level: %v", report.PrivacyLevel)
	}

	sparsity, err := getSparsityForReport(metric, report)
	if err != nil {
		return params, err
	}

	key, err := getBestMappedKey(epsilon, r.constants.population, sparsity, &r.mapped)
	if err != nil {
		return params, err
	}

	params, ok = r.paramMap[key]
	if !ok {
		return params, fmt.Errorf("No params found for key: (epsilon=%f, population=%d, sparsity=%d)", key.epsilon, key.population, key.sparsity)
	}

	return r.paramMap[key], nil
}

// Compute the sparsity for a given |metric| and |report|.
// TODO(pesk, azani) This is mostly a placeholder for now. Add cases for all Cobalt 1.1 report types.
func getSparsityForReport(metric *config.MetricDefinition, report *config.ReportDefinition) (sparsity uint64, err error) {
	switch report.ReportType {
	case config.ReportDefinition_UNIQUE_DEVICE_COUNTS:
		switch report.LocalAggregationProcedure {
		case config.ReportDefinition_SELECT_FIRST:
			sparsity = 1
		case config.ReportDefinition_SELECT_MOST_COMMON:
			sparsity = 1
		case config.ReportDefinition_AT_LEAST_ONCE:
			sparsity = uint64(metric.EventCodeBufferMax)
		default:
			return sparsity, fmt.Errorf("Unexpected LocalAggregationProcedure %v", report.LocalAggregationProcedure)
		}
	default:
		return sparsity, fmt.Errorf("Unsupported report type %v", report.ReportType)
	}
	return sparsity, nil
}

// Returns the privacyEncodingParamsKey{e, p, s} with the following properties:
// - |e| is the greatest mapped epsilon value which is *less than or equal* to |epsilon|
// - |p| is the greatest mapped population value which is *less than or equal to* |population|
// - |s| is the least mapped sparsity value which is *greater than or equal to* |sparsity|
// or returns an error if this is not possible (e.g. |epsilon| is smaller than all mapped epsilon values).
//
// This ensures that the returned parameters will provide |epsilon| (shuffled) differential privacy, or better.
func getBestMappedKey(epsilon float64, population uint64, sparsity uint64, mapped *paramKeyComponents) (key privacyEncodingParamsKey, err error) {
	e, err := findFloat64Leq(epsilon, mapped.epsilons)
	if err != nil {
		return key, err
	}

	p, err := findUint64Leq(population, mapped.populations)
	if err != nil {
		return key, err
	}

	s, err := findUint64Geq(sparsity, mapped.sparsities)
	if err != nil {
		return key, err
	}

	return privacyEncodingParamsKey{e, p, s}, nil
}

// If |x| is smaller than the least element of |vals|, returns a non-nil error.
// Otherwise, the returned |y| is the greatest element of |vals| which is less than or equal to |x|.
func findFloat64Leq(x float64, vals []float64) (y float64, err error) {
	if len(vals) == 0 {
		return y, fmt.Errorf("List of values is empty")
	}
	i := sort.Search(len(vals), func(i int) bool { return vals[i] > x })

	if i > 0 {
		return vals[i-1], nil
	} else {
		return y, fmt.Errorf("Input %v is outside the valid range", x)
	}
}

// If |x| is smaller than the least element of |vals|, returns a non-nil error.
// Otherwise, the returned |y| is the greatest element of |vals| which is less than or equal to |x|.
func findUint64Leq(x uint64, vals []uint64) (y uint64, err error) {
	if len(vals) == 0 {
		return y, fmt.Errorf("List of values is empty")
	}
	i := sort.Search(len(vals), func(i int) bool { return vals[i] > x })

	if i > 0 {
		return vals[i-1], nil
	} else {
		return y, fmt.Errorf("Input %v is outside the valid range", x)
	}
}

// If |x| is larger than the greatest element of |vals|, returns a non-nil error.
// Otherwise, the returned |y| is the least element of |vals| which is greater than or equal to |x|.
func findUint64Geq(x uint64, vals []uint64) (y uint64, err error) {
	if len(vals) == 0 {
		return y, fmt.Errorf("List of values is empty")
	}
	i := sort.Search(len(vals), func(i int) bool { return vals[i] >= x })

	if i < len(vals) {
		return vals[i], nil
	} else {
		return y, fmt.Errorf("Input %v is outside the valid range", x)
	}
}
