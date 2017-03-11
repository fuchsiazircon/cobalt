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

// Unit tests for testing both MemStore and PersistentStore interfaces

package report_client

import (
	"math"
	"testing"

	"analyzer/report_master"
	"cobalt"
)

const customerId = 1
const projectId = 2
const reportConfigId = 3
const firstDayIndex = 4
const lastDayIndex = 5

var stringValuePart1 = cobalt.ValuePart{
	Data: &cobalt.ValuePart_StringValue{
		StringValue: "String Value 1",
	},
}

var stringValuePart2 = cobalt.ValuePart{
	Data: &cobalt.ValuePart_StringValue{
		StringValue: "String Value 2",
	},
}

var intValuePart1 = cobalt.ValuePart{
	Data: &cobalt.ValuePart_IntValue{
		IntValue: 42,
	},
}

var intValuePart2 = cobalt.ValuePart{
	Data: &cobalt.ValuePart_IntValue{
		IntValue: 43,
	},
}

var successfulReport = report_master.Report{
	Metadata: &report_master.ReportMetadata{
		State: report_master.ReportState_COMPLETED_SUCCESSFULLY,
	},
	Rows: &report_master.ReportRows{
		Rows: []*report_master.ReportRow{
			&report_master.ReportRow{
				Value:         &stringValuePart1,
				CountEstimate: 101.1,
				StdError:      3.14,
			},
			&report_master.ReportRow{
				Value1:        &stringValuePart2,
				CountEstimate: 102.2,
				StdError:      3.14,
			},
			&report_master.ReportRow{
				Value2:        &intValuePart1,
				CountEstimate: 103.3,
				StdError:      3.14,
			},
			&report_master.ReportRow{
				Value2:        &intValuePart2,
				CountEstimate: 104.4,
				StdError:      3.14,
			},
			&report_master.ReportRow{
				Value:         &stringValuePart1,
				Value2:        &intValuePart1,
				CountEstimate: 105.5,
				StdError:      3.14,
			},
			&report_master.ReportRow{
				Value:         &stringValuePart2,
				Value2:        &intValuePart2,
				CountEstimate: 106.6,
				StdError:      3.14,
			},
		},
	},
}

// fakeReportMasterStub implements ReportMasterStub by storing the arguments
// so that a test may inspect them and returning pre-specified responses.
type fakeReportMasterStub struct {
	startReportRequest  report_master.StartReportRequest
	startReportResponse report_master.StartReportResponse

	getReportRequest report_master.GetReportRequest
	report           report_master.Report
}

func (f *fakeReportMasterStub) StartReport(request *report_master.StartReportRequest) (*report_master.StartReportResponse, error) {
	f.startReportRequest = *request
	return &f.startReportResponse, nil
}

func (f *fakeReportMasterStub) GetReport(request *report_master.GetReportRequest) (*report_master.Report, error) {
	f.getReportRequest = *request
	return &f.report, nil
}

func makeFakeClient() (reportClient ReportClient, fakeStub *fakeReportMasterStub) {
	fakeStub = new(fakeReportMasterStub)
	reportClient = ReportClient{
		CustomerId: customerId,
		ProjectId:  projectId,
		stub:       fakeStub,
	}
	return
}

func TestStartCompleteReport(t *testing.T) {
	reportClient, fakeStub := makeFakeClient()
	fakeStub.startReportResponse.ReportId = "my-report-id"
	reportId, err := reportClient.StartCompleteReport(reportConfigId)
	if err != nil {
		t.Errorf("Error returned from StartReport: %v", err)
	}
	if fakeStub.startReportRequest.CustomerId != customerId {
		t.Errorf("CustomerId=%s", fakeStub.startReportRequest.CustomerId)
	}
	if fakeStub.startReportRequest.ProjectId != projectId {
		t.Errorf("ProjectId=%s", fakeStub.startReportRequest.ProjectId)
	}
	if fakeStub.startReportRequest.ReportConfigId != reportConfigId {
		t.Errorf("ReportconfigId=%s", fakeStub.startReportRequest.ReportConfigId)
	}
	if fakeStub.startReportRequest.FirstDayIndex != 0 {
		t.Errorf("FirstDayIndex=%s", fakeStub.startReportRequest.FirstDayIndex)
	}
	if fakeStub.startReportRequest.LastDayIndex != math.MaxUint32 {
		t.Errorf("LastDayIndex=%s", fakeStub.startReportRequest.LastDayIndex)
	}
	if reportId != "my-report-id" {
		t.Errorf("reportId=%s", reportId)
	}
}

func TestStartReport(t *testing.T) {
	reportClient, fakeStub := makeFakeClient()
	fakeStub.startReportResponse.ReportId = "my-report-id"
	reportId, err := reportClient.StartReport(reportConfigId, firstDayIndex, lastDayIndex)
	if err != nil {
		t.Errorf("Error returned from StartReport: %v", err)
	}
	if fakeStub.startReportRequest.CustomerId != customerId {
		t.Errorf("CustomerId=%s", fakeStub.startReportRequest.CustomerId)
	}
	if fakeStub.startReportRequest.ProjectId != projectId {
		t.Errorf("ProjectId=%s", fakeStub.startReportRequest.ProjectId)
	}
	if fakeStub.startReportRequest.ReportConfigId != reportConfigId {
		t.Errorf("ReportconfigId=%s", fakeStub.startReportRequest.ReportConfigId)
	}
	if fakeStub.startReportRequest.FirstDayIndex != firstDayIndex {
		t.Errorf("FirstDayIndex=%s", fakeStub.startReportRequest.FirstDayIndex)
	}
	if fakeStub.startReportRequest.LastDayIndex != lastDayIndex {
		t.Errorf("LastDayIndex=%s", fakeStub.startReportRequest.LastDayIndex)
	}
	if reportId != "my-report-id" {
		t.Errorf("reportId=%s", reportId)
	}
}

func TestWriteCSVReport(t *testing.T) {

}
