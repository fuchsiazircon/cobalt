// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

package config_validator

import (
	"config"
	"time"
)

func makeMetric(id uint32, fields []config.SystemProfileField) *config.Metric {
	return &config.Metric{
		Id:                 id,
		CustomerId:         1,
		ProjectId:          1,
		SystemProfileField: fields,
	}
}

func makeReport(id, metricId uint32, fields []config.SystemProfileField) *config.ReportConfig {
	return &config.ReportConfig{
		Id:                 id,
		MetricId:           metricId,
		CustomerId:         1,
		ProjectId:          1,
		SystemProfileField: fields,
	}
}

func makeValidMetadata() config.MetricDefinition_Metadata {
	return config.MetricDefinition_Metadata{
		ExpirationDate:  time.Now().AddDate(1, 0, 0).Format(dateFormat),
		Owner:           []string{"google@example.com"},
		MaxReleaseStage: config.ReleaseStage_DEBUG,
	}
}

func makeValidMetric() config.MetricDefinition {
	return makeValidMetricWithNameAndId("the_metric_name", 1)
}

func makeValidMetricWithDimension(numDimensions int) config.MetricDefinition {
	return makeValidMetricWithNameIdAndDimension("the_metric_name", 1, numDimensions)
}

func makeValidMetricWithNameAndId(name string, id uint32) config.MetricDefinition {
	return makeValidMetricWithNameIdAndDimension(name, id, 1)
}

// makeValidMetric returns a valid instance of config.MetricDefinition which
// can be modified to fail various validation checks for testing purposes.
func makeValidMetricWithNameIdAndDimension(name string, id uint32, numDimensions int) config.MetricDefinition {
	metadata := makeValidMetadata()
	metricDefinition := config.MetricDefinition{
		Id:         id,
		MetricName: name,
		MetricType: config.MetricDefinition_EVENT_COUNT,
		MetaData:   &metadata,
	}
	for i := 0; i < numDimensions; i++ {
		metricDefinition.MetricDimensions = append(metricDefinition.MetricDimensions, &config.MetricDefinition_MetricDimension{
			Dimension:  "Dimension 1",
			EventCodes: map[uint32]string{1: "hello_world"},
		})
	}
	return metricDefinition
}
