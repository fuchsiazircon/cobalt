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

// Given a |metric| and |report|, estimates the report row error using the
// configured PrivacyLevel for epsilon.
func (e *ErrorCalculator) Estimate(metric *config.MetricDefinition, report *config.ReportDefinition) (estimate float64, err error) {
	epsilon, ok := e.calc.constants.epsilonForPrivacyLevel[report.PrivacyLevel]
	if !ok {
		return -1, fmt.Errorf("No epsilon found for privacy level: %v", report.PrivacyLevel)
	}

	res, err := e.EstimateWithEpsilon(metric, report, epsilon)
	return res, err
}

// Given a |metric|, |report|, and |targetEpsilon|, estimates the report row error.
func (e *ErrorCalculator) EstimateWithEpsilon(metric *config.MetricDefinition, report *config.ReportDefinition, targetEpsilon float64) (estimate float64, err error) {
	sparsity, err := getSparsityForReport(metric, report)
	if err != nil {
		return -1, err
	}

	params, err := e.calc.GetPrivacyEncodingParams(targetEpsilon, sparsity)
	if err != nil {
		return -1, err
	}

	res, err := estimateError(report.GetReportType(), params.probBitFlip)
	return res, err
}

// Estimate the error for the given |reportType| and |probBitFlip|.
//
// TODO(jaredweinstein): implement estimates for other report types.
func estimateError(reportType config.ReportDefinition_ReportType, probBitFlip float64) (estimate float64, err error) {
	switch reportType {
	case config.ReportDefinition_UNIQUE_DEVICE_COUNTS:
		return rootMeanSquareError(probBitFlip), nil
	default:
		reportType := config.ReportDefinition_ReportType_name[int32(reportType)]
		return -1, fmt.Errorf("No error estimates for reports of type %s", reportType)
	}
}

/// Compute the RMSE given a report's |probBitFlip|.
func rootMeanSquareError(probBitFlip float64) float64 {
	return math.Sqrt(2) * probBitFlip
}
