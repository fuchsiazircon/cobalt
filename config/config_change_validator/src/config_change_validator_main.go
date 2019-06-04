// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// This file contains a program that compares two binary encoded CobaltRegistry,
// and validates that the changes between them are backwards compatible. In
// general, this tool is designed to verify that changes are okay to be merged
// into master.

package main

import (
	"config"
	"flag"
	"io/ioutil"
	"validator"

	"github.com/golang/glog"
	"github.com/golang/protobuf/proto"
)

var (
	oldCfg    = flag.String("old_config", "", "Path of the old generated config.")
	newCfg    = flag.String("new_config", "", "Path of the new generated config.")
	commitMsg = flag.String("commit_msg", "", "The commit message of the change that is being verified.")
)

func check(e error) {
	if e != nil {
		panic(e)
	}
}

func readConfig(fname string) (out config.CobaltRegistry, err error) {
	data, err := ioutil.ReadFile(fname)
	if err != nil {
		return
	}

	err = proto.Unmarshal(data, &out)

	return out, err
}

func main() {
	flag.Parse()

	if (*oldCfg == "") || (*newCfg == "") {
		glog.Exit("Both 'old_config' and 'new_config' are required")
	}

	old, err := readConfig(*oldCfg)
	check(err)

	n, err := readConfig(*newCfg)
	check(err)

	check(validator.CompareConfigs(&old, &n, validator.ShouldSkipCompatibilityChecks(*commitMsg)))
}
