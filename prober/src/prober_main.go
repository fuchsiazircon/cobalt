// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// Prober scrapes the results page from a LUCI Scheduler, and returns
// information about recent successful/failed builds.
package main

import (
	"flag"
	"fmt"
	"io"
	"net/http"

	"golang.org/x/net/html"
)

var (
	luciSchedulerUri    = flag.String("luci_scheduler_uri", "", "The uri to fetch build statuses from")
	buildLookbackWindow = flag.Uint("build_lookback_window", 10, "The number of runs to look back at for counting successes")
)

func main() {
	flag.Parse()

	resp, err := http.Get(*luciSchedulerUri)
	if err != nil {
		panic(err)
	}
	defer resp.Body.Close()
	tokenizer := html.NewTokenizer(resp.Body)
	var statuses []bool

loop:
	for {
		tt := tokenizer.Next()
		switch tt {
		case html.ErrorToken:
			if tokenizer.Err() != io.EOF {
				panic(tokenizer.Err())
			}
			break loop
		case html.StartTagToken:
			tn, hasAttr := tokenizer.TagName()
			var key, val []byte
			for hasAttr {
				key, val, hasAttr = tokenizer.TagAttr()
				if string(tn) == "tr" && string(key) == "class" {
					switch string(val) {
					case "success":
						statuses = append(statuses, true)
					case "danger":
						statuses = append(statuses, false)
					}
				}
			}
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
