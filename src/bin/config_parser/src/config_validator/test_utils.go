package config_validator

import (
	"config"
  "time"
)

func makeValidMetadata() config.MetricDefinition_Metadata {
	return config.MetricDefinition_Metadata{
		ExpirationDate:  time.Now().AddDate(1, 0, 0).Format(dateFormat),
		Owner:           []string{"google@example.com"},
		MaxReleaseStage: config.ReleaseStage_DEBUG,
	}
}

func makeValidCobalt10BaseMetric(t config.MetricDefinition_MetricType) config.MetricDefinition {
	metadata := makeValidMetadata()
	return config.MetricDefinition{
		Id:         1,
		MetricName: "the_metric_name",
		MetaData:   &metadata,
		MetricType: t,
	}
}
