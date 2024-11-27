package config_parser

import (
	"config"
	"fmt"
	"testing"
)

func TestExpandEventVectorBufferMax(t *testing.T) {
	rep := config.ReportDefinition{
		LocalAggregationProcedure: config.ReportDefinition_SELECT_FIRST,
		EventVectorBufferMax:      0,
	}
	expandDefaultsForReport(&rep)
	if rep.EventVectorBufferMax != 1 {
		t.Errorf("Failed to set EventVectorBufferMax to default")
	}

	rep = config.ReportDefinition{
		LocalAggregationProcedure: config.ReportDefinition_SELECT_FIRST,
		EventVectorBufferMax:      100,
	}
	expandDefaultsForReport(&rep)
	if rep.EventVectorBufferMax != 100 {
		t.Errorf("Overrode EventVectorBufferMax from the value set in the registry")
	}

	rep = config.ReportDefinition{
		LocalAggregationProcedure: config.ReportDefinition_AT_LEAST_ONCE,
		EventVectorBufferMax:      0,
	}
	expandDefaultsForReport(&rep)
	if rep.EventVectorBufferMax == 1 {
		t.Errorf("Expanded EventVectorBufferMax default for non SELECT_FIRST procedure")
	}
}

func TestExpandIntegerBucketStepMultiplierFloatForMetric(t *testing.T) {
	metric := config.MetricDefinition{
		MetricType: config.MetricDefinition_INTEGER_HISTOGRAM,
		IntBuckets: &config.IntegerBuckets{
			Buckets: &config.IntegerBuckets_Exponential{
				Exponential: &config.ExponentialIntegerBuckets{
					Floor:          0,
					NumBuckets:     0,
					InitialStep:    10,
					StepMultiplier: 2,
				},
			},
		},
	}

	projectConfig := config.ProjectConfigFile{
		MetricDefinitions: []*config.MetricDefinition{&metric},
	}

	projectConfigData := ProjectConfigData{
		ProjectConfigFile: &projectConfig,
	}

	expandDefaultsForConfig(&projectConfigData)
	if metric.IntBuckets.GetExponential().StepMultiplierFloat != 2.0 {
		t.Errorf("Failed to set step_multiplier_float to StepMultiplier")
	}
}

func TestExpandIntegerBucketStepMultiplierFloatForUniqueDeviceHistogramsReport(t *testing.T) {
	integerMetric := config.MetricDefinition{
		MetricType: config.MetricDefinition_INTEGER,
	}

	uniqueDeviceHistogramReport := config.ReportDefinition{
		ReportType: config.ReportDefinition_UNIQUE_DEVICE_HISTOGRAMS,
		IntBuckets: &config.IntegerBuckets{
			Buckets: &config.IntegerBuckets_Exponential{
				Exponential: &config.ExponentialIntegerBuckets{
					Floor:          0,
					NumBuckets:     0,
					InitialStep:    10,
					StepMultiplier: 2,
				},
			},
		},
	}

	expandDefaultsForIntegerHistogramReport(&uniqueDeviceHistogramReport, &integerMetric)
	if uniqueDeviceHistogramReport.IntBuckets.GetExponential().StepMultiplierFloat != 2.0 {
		t.Errorf("Failed to set step_multiplier_float to the value of step_multiplier for Unique Device Histogram report")
	}
}

func TestExpandIntegerBucketStepMultiplierFloatForHourlyValueHistogramsReport(t *testing.T) {
	integerMetric := config.MetricDefinition{
		MetricType: config.MetricDefinition_INTEGER,
	}

	hourlyValueHistogramReport := config.ReportDefinition{
		ReportType: config.ReportDefinition_HOURLY_VALUE_HISTOGRAMS,
		IntBuckets: &config.IntegerBuckets{
			Buckets: &config.IntegerBuckets_Exponential{
				Exponential: &config.ExponentialIntegerBuckets{
					Floor:          0,
					NumBuckets:     0,
					InitialStep:    10,
					StepMultiplier: 2,
				},
			},
		},
	}

	expandDefaultsForIntegerHistogramReport(&hourlyValueHistogramReport, &integerMetric)
	if hourlyValueHistogramReport.IntBuckets.GetExponential().StepMultiplierFloat != 2.0 {
		t.Errorf("Failed to set step_multiplier_float to the value of step_multiplier for Hourly Value Histogram report")
	}
}

// Tests that step_multiplier_float is set to the value of step_multiplier for fleetwide histogram report from interger/occurence metric.
func TestExpandIntegerBucketStepMultiplierFloatForFleetwideHistogramsReport(t *testing.T) {
	integerMetric := config.MetricDefinition{
		MetricType: config.MetricDefinition_INTEGER,
	}

	fleetwideHistogramReport := config.ReportDefinition{
		ReportType: config.ReportDefinition_FLEETWIDE_HISTOGRAMS,
		IntBuckets: &config.IntegerBuckets{
			Buckets: &config.IntegerBuckets_Exponential{
				Exponential: &config.ExponentialIntegerBuckets{
					Floor:          0,
					NumBuckets:     0,
					InitialStep:    10,
					StepMultiplier: 2,
				},
			},
		},
	}

	expandDefaultsForIntegerHistogramReport(&fleetwideHistogramReport, &integerMetric)
	if fleetwideHistogramReport.IntBuckets.GetExponential().StepMultiplierFloat != 2.0 {
		t.Errorf("Failed to set step_multiplier_float to the value of step_multiplier for Fleetwide Histogram report")
	}
}

// Tests that step_multiplier_float is not expanded for fleetwide histogram report from interger histogram metric.
func TestSkipExpandIntegerBucketStepMultiplierFloatForFleetwideHistogramsReport(t *testing.T) {
	intHistogramMetric := config.MetricDefinition{
		MetricType: config.MetricDefinition_INTEGER_HISTOGRAM,
		IntBuckets: &config.IntegerBuckets{
			Buckets: &config.IntegerBuckets_Exponential{
				Exponential: &config.ExponentialIntegerBuckets{
					Floor:          0,
					NumBuckets:     0,
					InitialStep:    10,
					StepMultiplier: 2,
				},
			},
		},
	}

	noBucketFleetwideHistogramReport := config.ReportDefinition{
		ReportType: config.ReportDefinition_FLEETWIDE_HISTOGRAMS,
	}

	expandDefaultsForIntegerHistogramReport(&noBucketFleetwideHistogramReport, &intHistogramMetric)
	if noBucketFleetwideHistogramReport.IntBuckets != nil {
		t.Errorf("IntBucket should not be redefined in Fleetwide Histogram report for Integer Histogram metric")
	}
}

var expandDefaultsTest = []struct {
	ty     config.ReportDefinition_ReportType
	policy config.SystemProfileSelectionPolicy
}{
	{ty: config.ReportDefinition_FLEETWIDE_OCCURRENCE_COUNTS, policy: config.SystemProfileSelectionPolicy_REPORT_ALL},
	{ty: config.ReportDefinition_FLEETWIDE_HISTOGRAMS, policy: config.SystemProfileSelectionPolicy_REPORT_ALL},
	{ty: config.ReportDefinition_FLEETWIDE_MEANS, policy: config.SystemProfileSelectionPolicy_REPORT_ALL},
	{ty: config.ReportDefinition_UNIQUE_DEVICE_NUMERIC_STATS, policy: config.SystemProfileSelectionPolicy_REPORT_ALL},
	{ty: config.ReportDefinition_HOURLY_VALUE_NUMERIC_STATS, policy: config.SystemProfileSelectionPolicy_REPORT_ALL},
	{ty: config.ReportDefinition_STRING_COUNTS, policy: config.SystemProfileSelectionPolicy_REPORT_ALL},

	{ty: config.ReportDefinition_UNIQUE_DEVICE_COUNTS, policy: config.SystemProfileSelectionPolicy_SYSTEM_PROFILE_SELECTION_POLICY_UNSET},
	{ty: config.ReportDefinition_UNIQUE_DEVICE_HISTOGRAMS, policy: config.SystemProfileSelectionPolicy_SYSTEM_PROFILE_SELECTION_POLICY_UNSET},
	{ty: config.ReportDefinition_HOURLY_VALUE_HISTOGRAMS, policy: config.SystemProfileSelectionPolicy_SYSTEM_PROFILE_SELECTION_POLICY_UNSET},
}

func TestExpandSystemProfileSelectionDefaults(t *testing.T) {
	for _, tt := range expandDefaultsTest {
		t.Run(fmt.Sprintf("ReportType_%v", tt.ty), func(t *testing.T) {
			rep := config.ReportDefinition{
				ReportType:             tt.ty,
				SystemProfileSelection: config.SystemProfileSelectionPolicy_SYSTEM_PROFILE_SELECTION_POLICY_UNSET,
			}

			expandDefaultsForReport(&rep)

			if rep.SystemProfileSelection != tt.policy {
				t.Errorf("saw unexpected SystemProfileSelection, got %v, expected %v", rep.SystemProfileSelection, tt.policy)
			}
		})
	}
}

func TestNoOverrideSystemProfileSelectionDefaults(t *testing.T) {
	for _, tt := range expandDefaultsTest {
		t.Run(fmt.Sprintf("ReportType_%v", tt.ty), func(t *testing.T) {
			rep := config.ReportDefinition{
				ReportType:             tt.ty,
				SystemProfileSelection: config.SystemProfileSelectionPolicy_SELECT_FIRST,
			}
			if tt.policy == rep.SystemProfileSelection {
				rep.SystemProfileSelection = config.SystemProfileSelectionPolicy_SELECT_LAST
			}

			expandDefaultsForReport(&rep)

			if rep.SystemProfileSelection == tt.policy {
				t.Errorf("explicitly set SystemProfileSelection got overridden")
			}
		})
	}

}
