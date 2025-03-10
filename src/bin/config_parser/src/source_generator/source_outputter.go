
// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
// This file implements output formatting for the cobalt config parser.
package source_generator
import (
	"bytes"
	"config"
	"fmt"
	"reflect"
	"sort"
	"strconv"
	"strings"
)
type outputLanguage interface {
	getCommentPrefix() string
	supportsTypeAlias() bool
	writeExtraHeader(so *sourceOutputter, projectName, customerName string, namespaces []string)
	writeExtraFooter(so *sourceOutputter, projectName, customerName string, namespaces []string)
	writeEnumBegin(so *sourceOutputter, name ...string)
	writeEnumEntry(so *sourceOutputter, value uint32, name ...string)
	writeEnumAliasesBegin(so *sourceOutputter, name ...string)
	writeEnumAlias(so *sourceOutputter, name, from, to []string)
	writeEnumEnd(so *sourceOutputter, name ...string)
	writeEnumExport(so *sourceOutputter, enumName, name []string)
	writeTypeAlias(so *sourceOutputter, from, to []string)
	writeNamespacesBegin(so *sourceOutputter, namespaces []string, outputFilename string)
	writeNamespacesEnd(so *sourceOutputter, namespaces []string, outputFilename string)
	writeConstUint32(so *sourceOutputter, value uint32, name ...string)
	writeConstInt64(so *sourceOutputter, value int64, name ...string)
	writeConstFloat(so *sourceOutputter, value float32, name ...string)
	writeConstMap(so *sourceOutputter, value map[uint32]string, name ...string)
	writeStringConstant(so *sourceOutputter, value string, name ...string)
	writeStructBegin(so *sourceOutputter, name ...string)
	writeStructField(so *sourceOutputter, name, typeName []string)
	writeToVectorMethod(so *sourceOutputter, structName []string, fields [][]string)
	writeStructEnd(so *sourceOutputter)
}
type OutputFormatter func(c, filtered *config.CobaltRegistry) (outputBytes []byte, err error)
		so.writeLine("")
	}
	exponential := buckets.GetExponential()
	if exponential != nil {
		so.writeCommentFmt("Exponential bucket constants for %s", strings.Join(name, " "))
		name = append(name, "int buckets")
		so.language.writeConstInt64(so, exponential.Floor, append(name, "floor")...)
		so.language.writeConstUint32(so, exponential.NumBuckets, append(name, "num buckets")...)
		so.language.writeConstUint32(so, exponential.InitialStep, append(name, "initial step")...)
		so.language.writeConstFloat(so, exponential.StepMultiplierFloat, append(name, "step multiplier float")...)
		so.writeLine("")
	}
}
func (so *sourceOutputter) writeV1Constants(c *config.CobaltRegistry) error {
	metrics := make(map[string]idEntry)
	var reports []map[string]idEntry
	if len(c.Customers) > 1 || len(c.Customers[0].Projects) > 1 {
		return fmt.Errorf("Cobalt v1.0 output can only be used with a single project registry.")
	}
	so.writeNames(c)
	so.writeLine("")
	for i, metric := range c.Customers[0].Projects[0].Metrics {
		if metric.MetricName != "" {
			so.writeIntBuckets(metric.GetIntBuckets(), metric.MetricName)
			metrics[metric.MetricName] = idEntry{id: metric.Id, index: i}
			metric_reports := make(map[string]idEntry)
			for j, report := range metric.Reports {
				if report.ReportName != "" {
					so.writeIntBuckets(report.GetIntBuckets(), metric.MetricName, report.ReportName)
					metric_reports[fmt.Sprintf("%s %s", metric.MetricName, report.ReportName)] = idEntry{id: report.Id, index: j}
				}
			}
			reports = append(reports, metric_reports)
		}
	}
	so.writeIdConstants("Metric", metrics)
	if so.options.isForTesting() {
		for _, metric_reports := range reports {
			so.writeIdConstants("Report", metric_reports)
		}
	}
	var enums []EnumEntry
	for _, metric := range c.Customers[0].Projects[0].Metrics {
		if len(metric.MetricDimensions) > 0 {
			for i, md := range metric.MetricDimensions {
				events := make(map[uint32]string)
				for value, name := range md.EventCodes {
					events[value] = name
				}
				varname := "Metric Dimension " + strconv.Itoa(i)
				if md.Dimension != "" {
					varname = "Metric Dimension " + md.Dimension
				}
				found := false
				for i, e := range enums {
					if reflect.DeepEqual(e.events, events) && reflect.DeepEqual(e.aliases, md.EventCodeAliases) {
						enums[i].names = append(enums[i].names, EnumName{prefix: metric.MetricName, suffix: varname, addNameMap: so.options.shouldGenerateNameMapsFor(metric.Id)})
						found = true
						break
					}
				}
				if !found {
					enums = append(enums, EnumEntry{
						events:  events,
						aliases: md.EventCodeAliases,
						names: []EnumName{
							{
								prefix:     metric.MetricName,
								suffix:     varname,
								addNameMap: so.options.shouldGenerateNameMapsFor(metric.Id),
							},
						},
					})
				}
			}
		}
	}
	for _, e := range enums {
		so.writeEnum(e, c.Customers[0].Projects[0].ProjectName, enums)
	}
	for _, metric := range c.Customers[0].Projects[0].Metrics {
		definedDimensions := 0
		for _, md := range metric.MetricDimensions {
			if len(md.EventCodes) > 0 {
				definedDimensions += 1
			}
		}
		// If there are 2 or more MetricDimensions, we will generate a helper struct for managing them.
		if definedDimensions > 1 && definedDimensions == len(metric.MetricDimensions) {
			so.language.writeStructBegin(so, metric.MetricName, "event codes")
			fields := [][]string{}
			for i, md := range metric.MetricDimensions {
				if len(md.EventCodes) > 0 {
					name := "Dimension " + strconv.Itoa(i)
					varname := "Metric Dimension " + strconv.Itoa(i)
					if md.Dimension != "" {
						name = md.Dimension
						varname = "Metric Dimension " + md.Dimension
					}
					fields = append(fields, []string{name})
					so.language.writeStructField(so, []string{name}, []string{metric.MetricName, varname})
				}
			}
			so.language.writeToVectorMethod(so, []string{metric.MetricName, "event codes"}, fields)
			so.language.writeStructEnd(so)
			so.writeLine("")
		}
	}
	return nil
}
func (so *sourceOutputter) writeNames(c *config.CobaltRegistry) {
	so.language.writeStringConstant(so, c.Customers[0].CustomerName, "Customer Name")
	so.language.writeConstUint32(so, c.Customers[0].CustomerId, "Customer Id")
	so.language.writeStringConstant(so, c.Customers[0].Projects[0].ProjectName, "Project Name")
	so.language.writeConstUint32(so, c.Customers[0].Projects[0].ProjectId, "Project Id")
}
func (so *sourceOutputter) writeFile(c, filtered *config.CobaltRegistry) error {
	so.writeGenerationWarning()
	customer := ""
	project := ""
	for _, cust := range c.Customers {
		customer = strings.TrimLeft(customer+"_"+cust.CustomerName, "_")
		for _, proj := range cust.Projects {
			project = strings.TrimLeft(project+"_"+proj.ProjectName, "_")
		}
	}
	so.language.writeExtraHeader(so, customer, project, so.namespaces)
	so.language.writeNamespacesBegin(so, so.namespaces, so.outFilename)
	if len(c.Customers) == 1 && len(c.Customers[0].Projects) == 1 {
		if err := so.writeV1Constants(c); err != nil {
			return err
		}
	}
	b64Bytes, err := Base64Output(c, filtered)
	if err != nil {
		return err
	}
	if so.options.shouldGenerateConfigBase64() {
		so.writeComment("The base64 encoding of the bytes of a serialized CobaltRegistry proto message.")
		so.language.writeStringConstant(so, string(b64Bytes), so.varName)
	}
	so.language.writeNamespacesEnd(so, so.namespaces, so.outFilename)
	so.language.writeExtraFooter(so, customer, project, so.namespaces)
	return nil
}
func (so *sourceOutputter) getOutputFormatter() OutputFormatter {
	return func(c, filtered *config.CobaltRegistry) (outputBytes []byte, err error) {
		err = so.writeFile(c, filtered)
		return so.Bytes(), err
	}
}
func getOutputFormatter(format, namespace, goPackageName, varName string, options generatorOptions, outFilename string) (OutputFormatter, error) {
	namespaceList := []string{}
	if namespace != "" {
		namespaceList = strings.Split(namespace, ".")
	}
	switch format {
	case "bin":
		return BinaryOutput, nil
	case "b64":
		return Base64Output, nil
	case "cpp":
		return CppOutputFactory(varName, namespaceList, options), nil
	case "dart":
		return DartOutputFactory(varName, options), nil
	case "go":
		if goPackageName == "" {
			return nil, fmt.Errorf("no package name specified for go output formatter")
		}
		return GoOutputFactory(varName, goPackageName, options), nil
	case "java":
		return JavaOutputFactory(varName, namespaceList, options, outFilename), nil
	case "json":
		return JSONOutputFactory(), nil
	case "rust":
		return RustOutputFactory(varName, namespaceList, options), nil
	default:
		return nil, fmt.Errorf("'%v' is an invalid out_format parameter. 'bin', 'b64', 'cpp', 'dart', 'go', 'java', 'rust', and 'json' are the only valid values for out_format.", format)
	}
}
