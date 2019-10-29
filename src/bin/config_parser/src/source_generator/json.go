// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// This file implements outputLanguage for JSON
package source_generator

import (
	"encoding/json"
	"config"
)

type JSONRegistry struct {
	Customers []JSONCustomer	`json:"customers"`
}

type JSONCustomer struct {
	Name string			`json:"name"`
	Id uint32			`json:"id"`
	Projects []JSONProject		`json:"projects"`
}

type JSONProject struct {
	Name string			`json:"name"`
	Id uint32			`json:"id"`
	Contact string			`json:"project_contact"`
	Metrics []JSONMetric		`json:"metrics"`
}

type JSONMetric struct {
	Name string			`json:"name"`
	Id uint32			`json:"id"`
	MetricType string		`json:"metric_type"`
	Owners []string			`json:"owners"`
	ExpirationDate string		`json:"expiration_date"`
	Reports []JSONReport		`json:"reports"`
}

type JSONReport struct {
	Name string			`json:"name"`
	Id uint32			`json:"id"`
	ReportType string		`json:"report_type"`
	LocalPrivacyNoiseLevel string	`json:"local_privacy_noise_level"`
}

func formatReports(reportConfig []*config.ReportDefinition) ([]JSONReport) {
	var reportsFormatted []JSONReport
	for _, report := range reportConfig {
		reportsFormatted = append(reportsFormatted, JSONReport {
			Name: report.GetReportName(),
			Id: report.GetId(),
			ReportType: report.GetReportType().String(),
			LocalPrivacyNoiseLevel: report.GetLocalPrivacyNoiseLevel().String(),
		})
	}
	return reportsFormatted
}

func formatMetrics(metricConfig []*config.MetricDefinition) ([]JSONMetric) {
	var metricsFormatted []JSONMetric
	for _, metric := range metricConfig {
		var expirationDate string
		var owners []string
		if metric.GetMetaData() != nil {
			expirationDate = metric.GetMetaData().GetExpirationDate()
			owners = metric.GetMetaData().GetOwner()
		}
		reports := formatReports(metric.GetReports())

		metricsFormatted = append(metricsFormatted, JSONMetric {
			Name: metric.GetMetricName(),
			Id: metric.GetId(),
			MetricType: metric.GetMetricType().String(),
			Owners: owners,
			ExpirationDate: expirationDate,
			Reports: reports,
		})
	}
	return metricsFormatted
}

func formatProjects(projectConfig []*config.ProjectConfig) ([]JSONProject) {
	var projectsFormatted []JSONProject
	for _, proj := range projectConfig {
		metrics := formatMetrics(proj.GetMetrics())
		projectsFormatted = append(projectsFormatted, JSONProject {
			Name: proj.GetProjectName(),
			Id: proj.GetProjectId(),
			Contact: proj.GetProjectContact(),
			Metrics: metrics,
		})
	}
	return projectsFormatted
}

func formatCustomers(customerConfig []*config.CustomerConfig) ([]JSONCustomer) {
	var customersFormatted []JSONCustomer
	for _, customer := range customerConfig {
		projects := formatProjects(customer.GetProjects())
		customersFormatted = append(customersFormatted, JSONCustomer {
			Name: customer.GetCustomerName(),
			Id: customer.GetCustomerId(),
			Projects: projects,
		})
	}
	return customersFormatted
}

func formatRegistry(registryConfig *config.CobaltRegistry) (JSONRegistry) {
	customers := formatCustomers(registryConfig.GetCustomers())
	registryFormatted := JSONRegistry {
		Customers: customers,
	}
	return registryFormatted
}


// Outputs the registry contents in JSON
func JSONOutput(_, filtered *config.CobaltRegistry) (outputBytes []byte, err error) {
	JSONRegistry := formatRegistry(filtered)

	prefix := ""
	indent := "  "
	jsonBytes, err := json.MarshalIndent(JSONRegistry, prefix, indent)
	if err != nil { return nil, err }

	return jsonBytes, nil
}
