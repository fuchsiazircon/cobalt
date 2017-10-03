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
	"fmt"
	"yamlpb"
)

type projectConfig struct {
	customerName    string
	customerId      uint32
	projectName     string
	projectId       uint32
	contact         string
	metricConfigs   []config.Metric
	encodingConfigs []config.EncodingConfig
	reportConfigs   []config.ReportConfig
}

// Parses a list of metric configs from a YAML representation of a
// RegistedEncodings protobuf message and uses that data to populate the
// metricsConfig field of the provided projectConfig.
func parseMetricConfigs(y string, c *projectConfig) (err error) {
	r := config.RegisteredMetrics{}
	if err := yamlpb.UnmarshalString(y, &r); err != nil {
		return err
	}

	ids := map[uint32]bool{}
	for _, e := range r.Element {
		if ids[e.Id] {
			return fmt.Errorf("Metric id %v is repeated. Metric ids must be unique.", e.Id)
		}
		ids[e.Id] = true
		// TODO(azani): Probably check more things.

		e.CustomerId = c.customerId
		e.ProjectId = c.projectId
		c.metricConfigs = append(c.metricConfigs, *e)
	}

	return nil
}
