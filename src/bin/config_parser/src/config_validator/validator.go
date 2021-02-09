// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

package config_validator

import (
	"config"
	"config_parser"
	"errors"
	"fmt"
	"sort"
	"strings"
)

type validationErrors struct {
	ty     string
	errors map[string]error
}

func (ve *validationErrors) Error() string {
	if ve == nil {
		return ""
	}

	projects := []string{}
	for project := range ve.errors {
		projects = append(projects, project)
	}
	sort.Strings(projects)
	result := []string{}
	for _, project := range projects {
		var errs *validationErrors
		err := ve.errors[project]
		if errors.As(err, &errs) {
			// Indent the nested validationErrors
			errStr := strings.Join(strings.Split(err.Error(), "\n"), "\n  ")
			result = append(result, fmt.Sprintf("%s `%s`:\n  %v", ve.ty, project, errStr))
		} else {
			result = append(result, fmt.Sprintf("%s `%s`: %v", ve.ty, project, err.Error()))
		}
	}
	return strings.Join(result, "\n")
}

func newValidationErrors(ty string) validationErrors {
	return validationErrors{
		ty:     ty,
		errors: map[string]error{},
	}
}

func (ve validationErrors) err() error {
	if len(ve.errors) > 0 {
		return &ve
	}
	return nil
}

func ValidateProjectConfigs(configs []config_parser.ProjectConfig) error {
	projectErrors := newValidationErrors("customer/project")

	for _, c := range configs {
		if err := validateProjectConfig(&c); err != nil {
			projectErrors.errors[fmt.Sprintf("%s/%s", c.CustomerName, c.ProjectName)] = err
		}
	}

	return projectErrors.err()
}

func validateProjectConfig(c *config_parser.ProjectConfig) (err error) {
	if c.CobaltVersion == config_parser.CobaltVersion0 {
		return fmt.Errorf("Cobalt version 0.1 configs are no longer supported")
	}

	if err = validateConfiguredMetricDefinitions(c.ProjectConfig.MetricDefinitions); err != nil {
		return err
	}

	if err = validateReplacementMetricSaturation(c.ProjectConfig.MetricDefinitions); err != nil {
		return err
	}
	return nil
}

func validateReplacementMetricSaturation(metrics []*config.MetricDefinition) (err error) {
	hasAnyReplacementMetrics := false
	metricsMissingReplacement := []string{}
	unneededReplacements := []string{}

	for _, m := range metrics {
		if !config_parser.Cobalt11MetricTypesSet[m.MetricType] {
			if m.ReplacementMetricId != 0 || m.NoReplacementMetric != "" {
				hasAnyReplacementMetrics = true
			} else {
				metricsMissingReplacement = append(metricsMissingReplacement, m.MetricName)
			}
		} else {
			if m.ReplacementMetricId != 0 || m.NoReplacementMetric != "" {
				unneededReplacements = append(unneededReplacements, m.MetricName)
			}
		}
	}

	if hasAnyReplacementMetrics && len(metricsMissingReplacement) > 0 {
		return fmt.Errorf("the following metrics do not include replacement_metric_id or no_replacement_metric: %v", metricsMissingReplacement)
	}

	if len(unneededReplacements) > 0 {
		return fmt.Errorf("the following metrics have replacement_metric_id or no_replacement_metric specified, when it is not needed: %v", unneededReplacements)
	}
	return nil
}
