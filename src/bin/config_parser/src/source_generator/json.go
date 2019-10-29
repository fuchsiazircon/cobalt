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

func formatReports(filtered []*config.ReportDefinition) ([]JSONReport) {
	var reports []JSONReport
	for _, report := range filtered {
		reports = append(reports, JSONReport {
			Name: report.GetReportName(),
			Id: report.GetId(),
			ReportType: report.GetReportType().String(),
			LocalPrivacyNoiseLevel: report.GetLocalPrivacyNoiseLevel().String(),
		})
	}
	return reports
}

func formatMetrics(filtered []*config.MetricDefinition) ([]JSONMetric) {
	var metrics []JSONMetric
	for _, metric := range filtered {
		var expirationDate string
		var owners []string
		if metric.GetMetaData() != nil {
			expirationDate = metric.GetMetaData().GetExpirationDate()
			owners = metric.GetMetaData().GetOwner()
		}
		reports := formatReports(metric.GetReports())

		metrics = append(metrics, JSONMetric {
			Name: metric.GetMetricName(),
			Id: metric.GetId(),
			MetricType: metric.GetMetricType().String(),
			Owners: owners,
			ExpirationDate: expirationDate,
			Reports: reports,
		})
	}
	return metrics
}

func formatProjects(filtered []*config.ProjectConfig) ([]JSONProject) {
	var projects []JSONProject
	for _, proj := range filtered {
		metrics := formatMetrics(proj.GetMetrics())
		projects = append(projects, JSONProject {
			Name: proj.GetProjectName(),
			Id: proj.GetProjectId(),
			Contact: proj.GetProjectContact(),
			Metrics: metrics,
		})
	}
	return projects
}

func formatCustomers(filtered []*config.CustomerConfig) ([]JSONCustomer) {
	var customers []JSONCustomer
	for _, customer := range filtered {
		projects := formatProjects(customer.GetProjects())
		customers = append(customers, JSONCustomer {
			Name: customer.GetCustomerName(),
			Id: customer.GetCustomerId(),
			Projects: projects,
		})
	}
	return customers
}

func formatRegistry(filtered *config.CobaltRegistry) (JSONRegistry) {
	customers := formatCustomers(filtered.GetCustomers())
	registry := JSONRegistry {
		Customers: customers,
	}
	return registry
}


// Outputs the registry contents as in JSON
func JSONOutput(_, filtered *config.CobaltRegistry) (outputBytes []byte, err error) {
	JSONRegistry := formatRegistry(filtered)

	jsonBytes, err := json.MarshalIndent(JSONRegistry, "", "  ")
	if err != nil { return nil, err }

	return jsonBytes, nil
}
