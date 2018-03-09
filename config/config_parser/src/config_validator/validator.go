// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

package config_validator

import (
	"config"
)

func ValidateConfig(config *config.CobaltConfig) (err error) {
	err = validateSystemProfileFields(config)
	if err != nil {
		return
	}
	return nil
}
