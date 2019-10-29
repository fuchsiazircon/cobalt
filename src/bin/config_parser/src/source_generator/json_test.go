// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// Tests the constructors for formatting JSON output

package source_generator

import (
	"config"
	"reflect"
	"testing"
)

func TestConstructorsHandleNil(t *testing.T) {
	var emptyReport jsonReport
	if reflect.DeepEqual(emptyReport, makeJSONReport(nil)) == false {
		t.Errorf("makeJSONReport failed to return empty report on nil.")
	}
	var emptyMetric jsonMetric
	if reflect.DeepEqual(emptyMetric, makeJSONMetric(nil)) == false {
		t.Errorf("makeJSONMetric failed to return empty metric on nil.")
	}
	var emptyProject jsonProject
	if reflect.DeepEqual(emptyProject, makeJSONProject(nil)) == false {
		t.Errorf("makeJSONProject failed to return empty project on nil.")
	}
	var emptyCustomer jsonCustomer
	if reflect.DeepEqual(emptyCustomer, makeJSONCustomer(nil)) == false {
		t.Errorf("makeJSONCustomer failed to return empty customer on nil.")
	}
	var emptyRegistry jsonRegistry
	if reflect.DeepEqual(emptyRegistry, makeJSONRegistry(nil)) == false {
		t.Errorf("makeJSONRegistry failed to return empty registry on nil.")
	}
}

func TestMakeJSONReport(t *testing.T) {
	var name = "test_name"
	var id uint32 = 123456789
	source := config.ReportDefinition{
		ReportName:             name,
		Id:                     id,
		ReportType:             config.ReportDefinition_SIMPLE_OCCURRENCE_COUNT,
		LocalPrivacyNoiseLevel: config.ReportDefinition_NOISE_LEVEL_UNSET,
	}

	expected := jsonReport{
		Name:                   name,
		Id:                     id,
		ReportType:             "SIMPLE_OCCURRENCE_COUNT",
		LocalPrivacyNoiseLevel: "NOISE_LEVEL_UNSET",
	}

	output := makeJSONReport(&source)
	if reflect.DeepEqual(expected, output) == false {
		t.Errorf("makeJSONReport returned unexpected data")
	}
}

func TestMakeJSONMetric(t *testing.T) {
	var name = "test_name"
	var id uint32 = 123456789
	var owners = []string{"owners", "owner2"}
	var expirationDate = "2019/11/05"
	var reports = []*config.ReportDefinition{nil, nil}
	meta := config.MetricDefinition_Metadata{
		ExpirationDate: expirationDate,
		Owner:          owners,
	}
	source := config.MetricDefinition{
		MetricName: name,
		Id:         id,
		MetricType: config.MetricDefinition_EVENT_OCCURRED,
		MetaData:   &meta,
		Reports:    reports,
	}

	var emptyReports = []jsonReport{jsonReport{}, jsonReport{}}
	expected := jsonMetric{
		Name:           name,
		Id:             id,
		MetricType:     "EVENT_OCCURRED",
		Owners:         owners,
		ExpirationDate: expirationDate,
		Reports:        emptyReports,
	}

	output := makeJSONMetric(&source)
	if reflect.DeepEqual(expected, output) == false {
		t.Errorf("makeJSONMetric returned unexpected data")
	}
}

func TestMakeJSONMetricEmptyMetadata(t *testing.T) {
	var name = "test_name"
	var id uint32 = 123456789
	var reports = []*config.ReportDefinition{nil, nil}
	var meta config.MetricDefinition_Metadata
	source := config.MetricDefinition{
		MetricName: name,
		Id:         id,
		MetricType: config.MetricDefinition_EVENT_OCCURRED,
		MetaData:   &meta,
		Reports:    reports,
	}

	var emptyReports = []jsonReport{jsonReport{}, jsonReport{}}
	var owners []string
	expected := jsonMetric{
		Name:           name,
		Id:             id,
		MetricType:     "EVENT_OCCURRED",
		Owners:         owners,
		ExpirationDate: "",
		Reports:        emptyReports,
	}

	output := makeJSONMetric(&source)
	if reflect.DeepEqual(expected, output) == false {
		t.Errorf("makeJSONMetric returned unexpected data")
	}
}

func TestMakeJSONProject(t *testing.T) {
	var name = "test_name"
	var id uint32 = 123456789
	var metrics = []*config.MetricDefinition{nil, nil}
	var contact = "contact_test_string"
	source := config.ProjectConfig{
		ProjectName:    name,
		ProjectId:      id,
		Metrics:        metrics,
		ProjectContact: contact,
	}

	var emptyMetrics = []jsonMetric{jsonMetric{}, jsonMetric{}}
	expected := jsonProject{
		Name:    name,
		Id:      id,
		Contact: contact,
		Metrics: emptyMetrics,
	}

	output := makeJSONProject(&source)
	if reflect.DeepEqual(expected, output) == false {
		t.Errorf("makeJSONProject returned unexpected data")
	}
}

func TestMakeJSONCustomer(t *testing.T) {
	var name = "test_name"
	var id uint32 = 123456789
	var projects = []*config.ProjectConfig{nil, nil}
	source := config.CustomerConfig{
		CustomerName: name,
		CustomerId:   id,
		Projects:     projects,
	}

	var emptyProjects = []jsonProject{jsonProject{}, jsonProject{}}
	expected := jsonCustomer{
		Name:     name,
		Id:       id,
		Projects: emptyProjects,
	}

	output := makeJSONCustomer(&source)
	if reflect.DeepEqual(expected, output) == false {
		t.Errorf("makeJSONCustomer returned unexpected data")
	}
}

func TestMakeJSONRegistry(t *testing.T) {
	var customers = []*config.CustomerConfig{nil, nil}
	source := config.CobaltRegistry{
		Customers: customers,
	}

	var emptyProjects = []jsonCustomer{jsonCustomer{}, jsonCustomer{}}
	expected := jsonRegistry{
		Customers: emptyProjects,
	}

	output := makeJSONRegistry(&source)
	if reflect.DeepEqual(expected, output) == false {
		t.Errorf("makeJSONRegistry returned unexpected data")
	}
}
