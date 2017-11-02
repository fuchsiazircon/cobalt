// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

package config_parser

import (
	"fmt"
	"io/ioutil"
	"os"
	"path/filepath"
)

type configReader interface {
	ReadCustomerList() (string, error)
	ReadProjectConfig(customerName string, projectName string) (string, error)
}

type configDirReader struct {
	configDir string
}

func getConfigReaderForDir(configDir string) (r configReader, err error) {
	info, err := os.Stat(configDir)
	if err != nil {
		return nil, err
	}

	if !info.IsDir() {
		return nil, fmt.Errorf("%v is not a directory.", configDir)
	}

	return &configDirReader{configDir: configDir}, nil
}

func (r *configDirReader) ReadCustomerList() (string, error) {
	customerList, err := ioutil.ReadFile(filepath.Join(r.configDir, "customers.yaml"))
	if err != nil {
		return "", err
	}
	return string(customerList), nil
}

func (r *configDirReader) ReadProjectConfig(customerName string, projectName string) (string, error) {
	projectConfig, err := ioutil.ReadFile(filepath.Join(r.configDir, customerName, projectName, "config.yaml"))
	if err != nil {
		return "", err
	}
	return string(projectConfig), nil
}

func readConfig(r configReader, l *[]projectConfig) (err error) {
	customerListYaml, err := r.ReadCustomerList()
	if err != nil {
		return err
	}

	if err = parseCustomerList(customerListYaml, l); err != nil {
		return err
	}

	for _, c := range *l {
		if err = readProjectConfig(r, &c); err != nil {
			return fmt.Errorf("Error reading config for %v %v: %v", c.customerName, c.projectName, err)
		}
	}

	return nil
}

func readProjectConfig(r configReader, c *projectConfig) (err error) {
	configYaml, err := r.ReadProjectConfig(c.customerName, c.projectName)
	if err != nil {
		return err
	}
	return parseProjectConfig(configYaml, c)
}
