// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

package privacy

import (
	"config"
	"fmt"
	"math"
)

type ErrorCalculator struct {
	calc PrivacyEncodingParamsCalculator
}

// Additional variables to either override or augment the report definition.
type ErrorEstimationParams struct {
	epsilon    float64
	population uint64
}

// Public factory method for creating an ErrorCalculator given a
// PrivacyEncodingParamsCalculator.
func NewErrorCalculator(paramsCalc PrivacyEncodingParamsCalculator) *ErrorCalculator {
	return &ErrorCalculator{paramsCalc}
}

// Given a |metric|, |report|, and |params|, estimates the report row error.
//
// TODO(jaredweinstein): implement estimates for other report types.
func (e *ErrorCalculator) Estimate(metric *config.MetricDefinition, report *config.ReportDefinition, params ErrorEstimationParams) (estimate float64, err error) {
	epsilon := params.epsilon
	reportType := report.GetReportType()

	if epsilon == 0 {
		res, ok := e.calc.constants.epsilonForPrivacyLevel[report.PrivacyLevel]
		if !ok {
			return -1, fmt.Errorf("No epsilon found for privacy level: %v", report.PrivacyLevel)
		}
		epsilon = res
	}

	sparsity, err := getSparsityForReport(metric, report)
	if err != nil {
		return -1, err
	}

	population := params.population
	if population == 0 {
		population = e.calc.constants.population
	}

	privacyEncodingParams, err := e.calc.GetPrivacyEncodingParams(epsilon, population, sparsity)
	if err != nil {
		return -1, err
	}

	switch reportType {
	case config.ReportDefinition_UNIQUE_DEVICE_COUNTS:
		if params.population == 0 {
			return rootMeanSquareError(privacyEncodingParams.ProbBitFlip), nil
		}
		return rootMeanSquareErrorForPopulation(population, privacyEncodingParams.ProbBitFlip), nil
	default:
		reportType := config.ReportDefinition_ReportType_name[int32(reportType)]
		return -1, fmt.Errorf("No error estimates for reports of type %s", reportType)
	}
}

// Compute the RMSE given a report's |probBitFlip|.
func rootMeanSquareError(probBitFlip float64) float64 {
	return math.Sqrt(2) * probBitFlip
}

// Compute a higher accuracy RMSE given a report's |probBitFlip| and estimated |population| size.
func rootMeanSquareErrorForPopulation(population uint64, probBitFlip float64) float64 {
	return math.Sqrt(float64(population)*probBitFlip*(1-probBitFlip)) / (1 - 2*probBitFlip)
}
