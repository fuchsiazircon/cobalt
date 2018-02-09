// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// Prober scrapes the results page from a LUCI Scheduler, and returns
// information about recent successful/failed builds.
package main

import (
	"encoding/json"
	"flag"
	"fmt"
	"io/ioutil"
	"net/http"
	"net/url"
	"strconv"
)

var (
	buildLookbackWindow = flag.Uint64("build_lookback_window", 10, "The number of runs to look back at for counting successes")

	buildbucketApiBase = flag.String("buildbucket_api_base", "https://cr-buildbucket.appspot.com/_ah/api/buildbucket/v1/search", "The buildbucket api url")
	bucket             = flag.String("bucket", "luci.fuchsia.ci", "The buildbucket bucket. Fuchsia's bucket is luci.fuchsia.ci")
	builder            = flag.String("builder", "", "The builder to check the status for")
)

type BuildStatus struct {
	Status string `json:"status"`
	Result string `json:"result"`
}

type Builds struct {
	Builds []BuildStatus `json:"builds"`
}

func main() {
	flag.Parse()

	values := url.Values{}
	values.Add("bucket", *bucket)
	values.Add("max_builds", strconv.FormatUint(*buildLookbackWindow+1, 10))
	values.Add("tag", "builder:"+*builder)
	values.Add("fields", "builds(result,status)")

	reqUrl := *buildbucketApiBase + "?" + values.Encode()
	resp, err := http.Get(reqUrl)
	if err != nil {
		panic(err)
	}
	defer resp.Body.Close()

	response, err := ioutil.ReadAll(resp.Body)

	data := new(Builds)
	json.Unmarshal(response, &data)

	var statuses []bool
	for _, build := range data.Builds {
		if build.Status == "COMPLETED" {
			statuses = append(statuses, build.Result == "SUCCESS")
		}
	}

	successes := 0
	for _, status := range statuses[:*buildLookbackWindow] {
		if status {
			successes += 1
		}
	}
	fmt.Println(successes, "of last", *buildLookbackWindow, "runs succeeded")
	if statuses[0] {
		fmt.Println("Most recent probe: succeeded")
	} else {
		fmt.Println("Most recent probe: failed")
	}
}
