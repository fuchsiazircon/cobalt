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

package main

import (
	"bytes"
	"flag"
	"fmt"
	"os/exec"
	"strconv"
	"testing"
	"time"

	"report_client"
)

const (
	customerId = 1
	projectId  = 1

	urlMetricId  = 1
	hourMetricId = 2

	forculusEncodingConfigId    = 1
	basicRapporEncodingConfigId = 2

	forculusUrlReportConfigId     = 1
	basicRapporHourReportConfigId = 2

	hourMetricPartName = "hour"
	urlMetricPartName  = "url"
)

var (
	testAppPath     = flag.String("test_app_path", "", "The full path to the Cobalt test app binary.")
	analyzerUri     = flag.String("analyzer_uri", "", "The URI of the Analyzer Service.")
	shufflerUri     = flag.String("shuffler_uri", "", "The URI of the Shuffler.")
	reportMasterUri = flag.String("report_master_uri", "", "The URI of the Report Master.")

	reportClient *report_client.ReportClient
)

func init() {
	flag.Parse()

	reportClient = report_client.NewReportClient(customerId, projectId, *reportMasterUri, false, "")
}

// A ValuePart represents part of an input to the Cobalt encoder. It specifies
// that the specified integer or string should be encoded using the specified
// EncodingConfig and associated witht the specified metric part name.
type ValuePart struct {
	// The name of the metric part this value is for.
	partName string

	// The string representation of the value. If the value is of integer
	// type this should be the representation using strconv.Itoa.
	repr string

	// The EncodingConfig id.
	encoding uint32
}

// toString returns a string representation of the ValuePart in the form
// <partName>:<repr>:<encoding>. This is the form accepted as a flag to
// the Cobalt test application.
func (p *ValuePart) String() string {
	return p.partName + ":" + p.repr + ":" + strconv.Itoa(int(p.encoding))
}

// FlagString builds a string appropriate to use as a flag value to the Cobalt
// test application.
func flagString(values []ValuePart) string {
	var buffer bytes.Buffer
	for i := 0; i < len(values); i++ {
		if i > 0 {
			buffer.WriteString(",")
		}
		buffer.WriteString(values[i].String())
	}
	return buffer.String()
}

func sendObservations(metricId uint32, values []ValuePart, skipShuffler bool, numClients uint) error {
	cmd := exec.Command(*testAppPath,
		"-mode", "send-once",
		"-analyzer_uri", *analyzerUri,
		"-shuffler_uri", *shufflerUri,
		"-logtostderr", "-v=3",
		"-skip_shuffler", "true",
		"-metric", strconv.Itoa(int(metricId)),
		"-num_clients", strconv.Itoa(int(numClients)),
		"-values", flagString(values))
	stdoutStderr, err := cmd.CombinedOutput()
	fmt.Printf("%s\n", stdoutStderr)
	return err
}

func sendForculusUrlObservations(url string, numClients uint, t *testing.T) {
	values := []ValuePart{
		ValuePart{
			urlMetricPartName,
			url,
			forculusEncodingConfigId,
		},
	}
	if err := sendObservations(urlMetricId, values, true, numClients); err != nil {
		t.Errorf("url=%s, numClient=%d, err=%v", url, numClients, err)
	}
}

func sendBasicRapporHourObservations(hour int, numClients uint, t *testing.T) {
	values := []ValuePart{
		ValuePart{
			hourMetricPartName,
			strconv.Itoa(hour),
			basicRapporEncodingConfigId,
		},
	}
	if err := sendObservations(hourMetricId, values, true, numClients); err != nil {
		t.Errorf("hour=%d, numClient=%d, err=%v", hour, numClients, err)
	}
}

func getCSVReport(reportConfigId uint32, includeStdErr bool, t *testing.T) string {
	reportId, err := reportClient.StartCompleteReport(reportConfigId)
	if err != nil {
		t.Errorf("reportConfigId=%d, err=%v", reportConfigId, err)
	}

	report, err := reportClient.GetReport(reportId, 10*time.Second)
	if err != nil {
		t.Errorf("reportConfigId=%d, err=%v", reportConfigId, err)
	}

	csv, err := report_client.WriteCSVReportToString(report, includeStdErr)
	if err != nil {
		t.Errorf("reportConfigId=%d, err=%v", reportConfigId, err)
	}
	return csv
}

func TestForculusEncodingOfUrls(t *testing.T) {
	sendForculusUrlObservations("www.AAAA.com", 18, t)
	sendForculusUrlObservations("www.BBBB.com", 19, t)
	sendForculusUrlObservations("www.CCCC.com", 20, t)
	sendForculusUrlObservations("www.DDDD.com", 21, t)
	sendForculusUrlObservations("www.EEEE.com", 22, t)

	const expectedCSV = `www.CCCC.com,20.000
www.DDDD.com,21.000
www.EEEE.com,22.000
`

	csv := getCSVReport(forculusUrlReportConfigId, false, t)
	if csv != expectedCSV {
		t.Errorf("Got csv:[%s]", csv)
	}
}

func TestBasicRapporEncodingOfHours(t *testing.T) {
	sendBasicRapporHourObservations(8, 501, t)
	sendBasicRapporHourObservations(9, 1002, t)
	sendBasicRapporHourObservations(10, 503, t)
	sendBasicRapporHourObservations(16, 504, t)
	sendBasicRapporHourObservations(17, 1005, t)
	sendBasicRapporHourObservations(18, 506, t)

	const expectedCSV = `www.CCCC.com,20.000
www.DDDD.com,21.000
www.EEEE.com,22.000
`

	csv := getCSVReport(basicRapporHourReportConfigId, true, t)
	if csv != expectedCSV {
		t.Errorf("Got csv:[%s]", csv)
	}
}
