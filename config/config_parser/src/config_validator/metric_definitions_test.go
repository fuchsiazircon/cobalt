package config_validator

import (
	"config"
	"testing"
)

func TestValidateUniqueMetricId(t *testing.T) {
	metrics := []*config.MetricDefinition{
		&config.MetricDefinition{
			Id:         1,
			MetricName: "Hello",
		},
		&config.MetricDefinition{
			Id:         1,
			MetricName: "Blah",
		},
	}

	if err := validateConfiguredMetricDefinitions(metrics); err == nil {
		t.Error("Accepted metric definitions with identical ids.")
	}
}

func TestValidateMetricInvalidMetricName(t *testing.T) {
	metric := config.MetricDefinition{
		Id:         1,
		MetricName: "_int_name",
	}

	if err := validateMetricDefinition(metric); err == nil {
		t.Error("Accepted metric definition with invalid name.")
	}
}
