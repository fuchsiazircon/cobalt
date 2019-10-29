// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// This file implements outputLanguage for JSON
package source_generator

import (
	"encoding/json"
	"fmt"
	"config"
	"io/ioutil"
)

// Outputs the proto as serialized JSON
func JSONOutput(_, filtered *config.CobaltRegistry) (outputBytes []byte, err error) {
	jsonBytes, err := json.Marshal(filtered)
	if err != nil {
		return nil, err
	}
	return jsonBytes, nil
}
