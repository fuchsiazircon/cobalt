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

// This file contains the representation for the configuration of a cobalt
// project (See projectConfig) and a way to parse that configuration information
// from a yaml string.

package config_parser

import (
	"config"
	"fmt"
	"reflect"
	"strings"
	"yamlpb"

	"github.com/golang/glog"
	"github.com/golang/protobuf/descriptor"
	"github.com/golang/protobuf/proto"
)

type CobaltVersion int

const (
	// Cobalt version 0.1
	CobaltVersion0 = iota

	// Cobalt version 1.0
	CobaltVersion1
)

// Represents the configuration of a single project.
type ProjectConfig struct {
	CustomerName  string
	CustomerId    uint32
	ProjectName   string
	ProjectId     uint32
	Contact       string
	CobaltVersion CobaltVersion
	ProjectConfig config.ProjectConfigFile
}

// Parse the configuration for one project from the yaml string provided into
// the config field in ProjectConfig.
func parseProjectConfig(y string, c *ProjectConfig) (err error) {
	if err := yamlpb.UnmarshalString(y, &c.ProjectConfig); err != nil {
		return fmt.Errorf("Error while parsing yaml: %v", err)
	}

	// Set of encoding ids. Used to detect duplicates.
	encodingIds := map[uint32]bool{}

	for i, e := range c.ProjectConfig.EncodingConfigs {
		if encodingIds[e.Id] {
			return fmt.Errorf("Encoding id '%v' is repeated in encoding config entry number %v. Encoding ids must be unique.", e.Id, i)
		}
		encodingIds[e.Id] = true
		e.CustomerId = c.CustomerId
		e.ProjectId = uint32(c.ProjectId)
	}

	for _, e := range c.ProjectConfig.MetricConfigs {
		e.CustomerId = c.CustomerId
		e.ProjectId = uint32(c.ProjectId)
	}

	for _, e := range c.ProjectConfig.ReportConfigs {
		e.CustomerId = c.CustomerId
		e.ProjectId = uint32(c.ProjectId)
	}

	for _, e := range c.ProjectConfig.MetricDefinitions {
		e.CustomerId = c.CustomerId
		e.ProjectId = c.ProjectId
		// We should generate IDs
		if e.Id == 0 {
			e.Id = IdFromName(e.MetricName)
		}
		for _, r := range e.Reports {
			r.Id = IdFromName(r.ReportName)
		}
	}

	return nil
}

func FilterHideOnClient(c *config.CobaltConfig) {
	//fmt.Printf("Before: %+v", c)
	filterHideOnClient(reflect.ValueOf(c))
	//fmt.Printf("After: %+v", c)
	//glog.Exitf("BUTT")
}

func filterHideOnClient(rc reflect.Value) {
	switch rc.Kind() {
	case reflect.Ptr:
		if rc.IsNil() {
			return
		}

		_, message := descriptor.ForMessage(rc.Interface().(descriptor.Message))
		for _, field := range message.GetField() {
			foundField := -1
			search := "name=" + field.GetName() + ","
			for i := 0; i < rc.Elem().NumField(); i++ {
				if strings.Contains(rc.Elem().Type().Field(i).Tag.Get("protobuf"), search) {
					foundField = i
					break
				}
			}

			// If we can't find field, it might not be set in the struct.
			if foundField < 0 {
				continue
			}

			options_extension, err := proto.GetExtension(field.GetOptions(), config.E_CobaltOptions)
			if err == nil {
				options, ok := options_extension.(*config.CobaltOptions)
				if ok && options.HideOnClient {
					rc.Elem().Field(foundField).Set(reflect.Zero(rc.Elem().Field(foundField).Type()))
					continue
				}
			}

			filterHideOnClient(rc.Elem().Field(foundField))
		}
	case reflect.Array, reflect.Slice:
		for i := 0; i < rc.Len(); i++ {
			filterHideOnClient(rc.Index(i))
		}
	case reflect.Map:
		for _, k := range rc.MapKeys() {
			filterHideOnClient(rc.MapIndex(k))
		}
	case reflect.Uint32, reflect.String, reflect.Int32:
		return
	default:
		glog.Exitf("Jooping! %v", rc.Kind())
	}
}
