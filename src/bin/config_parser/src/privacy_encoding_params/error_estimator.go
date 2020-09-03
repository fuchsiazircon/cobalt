// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

package privacy_encoding_params

import (
	"config"
	"math"
)

type ErrorEstimator struct {
	calc PrivacyEncodingParamsCalculator
}

type ErrorEstimates struct {
}

func (e *ErrorEstimator) estimated_error(metric *config.MetricDefinition, report *config.ReportDefinition, targetEpsilon float64) (error float64, err error) {
	sparsity, err := getSparsityForReport(metric, report)
	if err != nil {
		return 0, err
	}
	params, err := e.calc.GetPrivacyEncodingParams(targetEpsilon, sparsity)
	if err != nil {
		return 0, err

	}
	switch report.GetReportType() {
	case config.ReportDefinition_UNIQUE_DEVICE_COUNTS:
		return rootMeanSquareError(params.probBitFlip), nil
	default:
		return 0, nil

	}
}

func rootMeanSquareError(probBitFlip float64) float64 {
	return math.Sqrt(2) * probBitFlip
}
