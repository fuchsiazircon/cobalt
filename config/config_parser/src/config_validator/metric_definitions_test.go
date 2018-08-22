package config_validator

import (
	"config"
	"testing"
)

func metricTypesExcept(remove ...config.MetricDefinition_MetricType) (s []config.MetricDefinition_MetricType) {
	types := map[config.MetricDefinition_MetricType]bool{}
	for t := range config.MetricDefinition_MetricType_name {
		types[config.MetricDefinition_MetricType(t)] = true
	}

	for _, r := range remove {
		delete(types, r)
	}
	delete(types, config.MetricDefinition_UNSET)

	for t, _ := range types {
		s = append(s, t)
	}

	return
}

// makeValidMetric returns a valid instance of config.MetricDefinition which
// can be modified to fail various validation checks for testing purposes.
func makeValidMetric() (metric config.MetricDefinition) {
	return config.MetricDefinition{
		Id:         1,
		MetricName: "the_metric_name",
		MetricType: config.MetricDefinition_EVENT_OCCURRED,
	}
}

// Test that makeValidMetric returns a valid metric.
func TestValidateMakeValidMetric(t *testing.T) {
	m := makeValidMetric()
	if err := validateMetricDefinition(m); err != nil {
		t.Errorf("Rejected valid metric: %v", err)
	}
}

// Test that repeated ids are rejected.
func TestValidateUniqueMetricId(t *testing.T) {
	m1 := makeValidMetric()
	m1.Id = 1
	m1.MetricName = "Hello"

	m2 := makeValidMetric()
	m2.Id = 1
	m2.MetricName = "Blah"

	metrics := []*config.MetricDefinition{&m1, &m2}

	if err := validateConfiguredMetricDefinitions(metrics); err == nil {
		t.Error("Accepted metric definitions with identical ids.")
	}
}

// Test that invalid names are rejected.
func TestValidateMetricInvalidMetricName(t *testing.T) {
	m := makeValidMetric()
	m.MetricName = "_invalid_name"

	if err := validateMetricDefinition(m); err == nil {
		t.Error("Accepted metric definition with invalid name.")
	}
}

func TestValidateZeroMetricId(t *testing.T) {
	m := makeValidMetric()
	m.Id = 0

	if err := validateMetricDefinition(m); err == nil {
		t.Error("Accepted metric definition with 0 id.")
	}
}

func TestValidateUnsetMetricType(t *testing.T) {
	m := makeValidMetric()
	m.MetricType = config.MetricDefinition_UNSET

	if err := validateMetricDefinition(m); err == nil {
		t.Error("Accepted metric definition with unset metric type.")
	}
}

// Test that max_event_type_index is only accepted to be set if the metric type is EVENT_OCCURRED.
func TestValidateMaxEventTypeIndexOnlySetIfEventOccurred(t *testing.T) {
	m := makeValidMetric()
	m.MaxEventTypeIndex = 10
	m.MetricType = config.MetricDefinition_EVENT_OCCURRED

	if err := validateMetricDefinition(m); err != nil {
		t.Error("Rejected valid metric definition with max_event_type_index set.")
	}

	for _, mt := range metricTypesExcept(config.MetricDefinition_EVENT_OCCURRED) {
		m.MetricType = mt
		if err := validateMetricDefinition(m); err == nil {
			t.Errorf("Accepted metric definition with type %s with max_event_type_index set.", mt)
		}
	}
}

// Test that max_event_type_index >= 1024 generates an error.
func TestValidateMaxEventTypeIndexTooBig(t *testing.T) {
	m := makeValidMetric()
	m.MaxEventTypeIndex = 1024

	if err := validateMetricDefinition(m); err == nil {
		t.Error("Accepted metric definition with too large a max_event_type_index.")
	}
}

func TestValidateIntBucketsSetOnlyForIntHistogram(t *testing.T) {
	m := makeValidMetric()
	m.IntBuckets = &config.IntegerBuckets{}
	m.MetricType = config.MetricDefinition_INT_HISTOGRAM

	if err := validateMetricDefinition(m); err != nil {
		t.Error("Rejected valid metric definition with int_buckets set.")
	}

	for _, mt := range metricTypesExcept(config.MetricDefinition_INT_HISTOGRAM) {
		m.MetricType = mt
		if err := validateMetricDefinition(m); err == nil {
			t.Errorf("Accepted metric definition with type %s with int_buckets set.", mt)
		}
	}
}
