package config_validator

import (
	"config"

	"fmt"
)

func ValidateConfig(config *config.CobaltConfig) (err error) {
	err = validateSystemProfileFields(config)
	if err != nil {
		return
	}
	return fmt.Errorf("Shoop da woop")
}

func containsSystemProfileField(metric *config.Metric, e config.SystemProfileField) bool {
	for _, a := range metric.SystemProfileField {
		if a == e {
			return true
		}
	}
	return false
}

func validateSystemProfileFields(config *config.CobaltConfig) error {
	for _, report := range config.ReportConfigs {
		for _, metric := range config.MetricConfigs {
			if metric.Id == report.MetricId && metric.CustomerId == report.CustomerId && metric.ProjectId == report.ProjectId {
				for _, field := range report.SystemProfileField {
					if !containsSystemProfileField(metric, field) {
						return fmt.Errorf("report (%d, %d, %d) uses SystemProfileField: %v, but metric %d does not supply it", report.CustomerId, report.ProjectId, report.Id, field, metric.Id)
					}
				}
			}
		}
	}
	return nil
}
