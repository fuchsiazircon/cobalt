// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

package config_validator

import (
	"config"
	"fmt"
)

func containsSystemProfileField(metric *config.Metric, e config.SystemProfileField) bool {
	for _, a := range metric.SystemProfileField {
		if a == e {
			return true
		}
	}
	return false
}

func systemProfileValidationError(customer, project, report, metric uint32, field config.SystemProfileField) error {
	return fmt.Errorf("report (%d, %d, %d) uses SystemProfileField: %v, but metric %d does not supply it", customer, project, report, field, metric)
}

func validateSystemProfileFields(config *config.CobaltConfig) error {
	for _, report := range config.ReportConfigs {
		for _, metric := range config.MetricConfigs {
			if metric.Id == report.MetricId && metric.CustomerId == report.CustomerId && metric.ProjectId == report.ProjectId {
				for _, field := range report.SystemProfileField {
					if !containsSystemProfileField(metric, field) {
						return systemProfileValidationError(report.CustomerId, report.ProjectId, report.Id, metric.Id, field)
					}
				}
			}
		}
	}
	return nil
}
