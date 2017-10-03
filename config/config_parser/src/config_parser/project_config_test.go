// Copyright 2017 The Fuchsia Authors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//    http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

package config_parser

import (
	"config"
	"reflect"
	"testing"
)

// Basic test for parseMetricConfigs.
func TestParseMetricConfigs(t *testing.T) {
	y := `
element:
- id: 1
  name: metric_name
  time_zone_policy: UTC
- id: 2
  name: other_metric_name
  time_zone_policy: LOCAL
`

	c := projectConfig{
		customerId: 1,
		projectId:  10,
	}
	if err := parseMetricConfigs(y, &c); err != nil {
		t.Error(err)
	}

	e := []config.Metric{
		config.Metric{
			CustomerId:     1,
			ProjectId:      10,
			Id:             1,
			Name:           "metric_name",
			TimeZonePolicy: config.Metric_UTC,
		},
		config.Metric{
			CustomerId:     1,
			ProjectId:      10,
			Id:             2,
			Name:           "other_metric_name",
			TimeZonePolicy: config.Metric_LOCAL,
		},
	}

	if !reflect.DeepEqual(e, c.metricConfigs) {
		t.Errorf("%v != %v", e, c.metricConfigs)
	}
}

// Test that non-unique metric ids are not accepted.
func TestParseMetricConfigsUniqueMetricId(t *testing.T) {
	y := `
element:
- id: 1
  name: metric_name
  time_zone_policy: UTC
- id: 1
  name: other_metric_name
  time_zone_policy: UTC
`

	c := projectConfig{
		customerId: 1,
		projectId:  10,
	}
	if err := parseMetricConfigs(y, &c); err == nil {
		t.Error("Accepted non-unique metric id.")
	}
}
