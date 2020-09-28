// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// This file reads a Cobalt Configuration in YAML format and uses the
// error_estimation package to output an error estimate for each relevant
// privacy level and corresponding epsilon value.

package main

import (
	"config"
	"flag"
	"fmt"
	"io/ioutil"
	"os"
	"privacy"
	"strconv"
	"text/tabwriter"

	"github.com/golang/glog"
	"github.com/golang/protobuf/proto"
)

var (
	registryProto  = flag.String("registry_proto", "", "File path of the serialized Cobalt registry.")
	privacyDir     = flag.String("privacy_config_dir", "", "Directory containing privacy configuration data.")
	epsilonFlag    = flag.Float64("epsilon", 0, "If set, estimates the error for the specified epsilon value.")
	populationFlag = flag.Int("population", 10000, "If set, estimates the error given the specified population estimate.")
)

var (
	privacyLevels = []config.ReportDefinition_PrivacyLevel{
		config.ReportDefinition_LOW_PRIVACY,
		config.ReportDefinition_MEDIUM_PRIVACY,
		config.ReportDefinition_HIGH_PRIVACY,
	}
)

// Input for each error estimation row.
type errorEstimationConfig struct {
	label   string
	epsilon float64
}

// Data for a single error estimate row.
type errorEstimate struct {
	config     errorEstimationConfig
	errorValue float64
}

// Loads the registry from the specified file location.
func readRegistry(fname string) (out config.CobaltRegistry, err error) {
	data, err := ioutil.ReadFile(fname)
	if err != nil {
		return
	}
	err = proto.Unmarshal(data, &out)
	return out, err
}

// Prints a list of estimates to the console structured as a table.
func prettyPrint(estimates []errorEstimate, report *config.ReportDefinition) {
	w := tabwriter.NewWriter(os.Stdout, 0, 0, 1, ' ', tabwriter.TabIndent)
	fmt.Printf("Report: %v\n", report.ReportName)
	fmt.Printf("Current Privacy Level: %v\n\n", report.PrivacyLevel)
	fmt.Fprintln(w, "Privacy Level\t| Epsilon\t| Estimated Error*\t|")
	fmt.Fprintln(w, "-------------\t+ -------\t+ ----------------\t+")
	for _, e := range estimates {
		fmt.Fprintf(w, "%v\t| %v\t| %.5v\t|\n", e.config.label, e.config.epsilon, e.errorValue)
	}
	fmt.Fprintln(w, "\n* Mean Squared Error for the 'active_count' field for each report row.")
	w.Flush()
}

// Confirms that required flags are provided and all flag values are valid.
func validateFlags() (err error) {
	flag.Parse()
	if *registryProto == "" {
		return fmt.Errorf("--registry_proto flag is required.")
	}
	if *privacyDir == "" {
		return fmt.Errorf("--privacy_config_dir flag is required.")
	}
	if flag.NArg() != 4 {
		return fmt.Errorf("You must specify customer, project, metric, and report id.")
	}
	if *epsilonFlag < 0 {
		return fmt.Errorf("--epsilon must be positive.")
	}
	if *populationFlag < 0 {
		return fmt.Errorf("--population must be positive.")
	}
	return nil
}

// Returns the metric and report specified by the flag arguments.
func loadReport(registry config.CobaltRegistry) (*config.MetricDefinition, *config.ReportDefinition, error) {
	var customer *config.CustomerConfig
	var project *config.ProjectConfig
	var metric *config.MetricDefinition
	var report *config.ReportDefinition

	ids := []uint64{}
	for i := 0; i < 4; i++ {
		id, err := strconv.ParseUint(flag.Arg(i), 10, 64)
		if err != nil {
			return nil, nil, fmt.Errorf("Failure converting id '%v' to integer.", flag.Arg(i))
		}
		ids = append(ids, id)
	}
	customerId := ids[0]
	projectId := ids[1]
	metricId := ids[2]
	reportId := ids[3]

	for _, c := range registry.GetCustomers() {
		if c.CustomerId == uint32(customerId) {
			customer = c
			break
		}
	}
	for _, p := range customer.GetProjects() {
		if p.ProjectId == uint32(projectId) {
			project = p
			break
		}
	}
	for _, m := range project.GetMetrics() {
		if m.Id == uint32(metricId) {
			metric = m
			break
		}
	}
	for _, r := range metric.GetReports() {
		if r.Id == uint32(reportId) {
			report = r
			break
		}
	}

	if report == nil {
		return nil, nil, fmt.Errorf("No report with id %v/%v/%v/%v", customerId, projectId, metricId, reportId)
	}
	return metric, report, nil
}

func main() {
	err := validateFlags()
	if err != nil {
		glog.Exit(err)
	}

	registry, err := readRegistry(*registryProto)
	if err != nil {
		glog.Exitf("Failed to read registry: %v", err)
	}

	metric, report, err := loadReport(registry)
	if err != nil {
		glog.Exitf("Failed to load report: %v", err)
	}

	epsilonPath := *privacyDir + "epsilons"
	populationPath := *privacyDir + "population"
	paramPath := *privacyDir + "privacy_encoding_params"
	paramsCalc, err := privacy.NewPrivacyEncodingParamsCalculator(epsilonPath, populationPath, paramPath)
	errorCalc := privacy.NewErrorCalculator(*paramsCalc)
	if err != nil {
		glog.Exitf("Failed to create PrivacyEncodingParamsCalculator: %v", err)
	}

	configs := []errorEstimationConfig{}
	for _, l := range privacyLevels {
		configs = append(configs, errorEstimationConfig{
			label:   l.String(),
			epsilon: paramsCalc.Constants.EpsilonForPrivacyLevel[l],
		})
	}
	if *epsilonFlag != 0 {
		configs = append(configs, errorEstimationConfig{
			label:   "CUSTOM",
			epsilon: *epsilonFlag,
		})
	}

	values := []errorEstimate{}
	for _, c := range configs {
		errorValue, err := errorCalc.Estimate(metric, report, c.epsilon, uint64(*populationFlag))
		if err != nil {
			glog.Exit(err)
		}
		values = append(values, errorEstimate{config: c, errorValue: errorValue})
	}

	prettyPrint(values, report)
	os.Exit(0)
}
