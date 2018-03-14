// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

package config_validator

import (
	"config"
	"fmt"
)

func validateConfiguredEncodings(config *config.CobaltConfig) (err error) {
	// Set of encoding ids. Used to detect duplicates.
	encodingIds := map[string]bool{}

	for i, encoding := range config.EncodingConfigs {
		encodingKey := formatId(encoding.CustomerId, encoding.ProjectId, encoding.Id)
		if encodingIds[encodingKey] {
			return fmt.Errorf("Encoding id %s is repeated in encoding config entry number %v. Encoding ids must be unique.", encodingKey, i+1)
		}
		encodingIds[encodingKey] = true

		if err = validateEncoding(encoding); err != nil {
			return fmt.Errorf("Error validating encoding %s: %v", encodingKey, err)
		}
	}

	return nil
}

func validateEncoding(encoding *config.EncodingConfig) (err error) {
	switch c := encoding.Config.(type) {
	case *config.EncodingConfig_Rappor:
		if c.Rappor.Prob_0Becomes_1 > c.Rappor.Prob_1Stays_1 {
			return fmt.Errorf("prob_0_becomes_1 should always be less than prob_1_stays_1 (%f > %f)", c.Rappor.Prob_0Becomes_1, c.Rappor.Prob_1Stays_1)
		}
		if c.Rappor.Prob_0Becomes_1 == c.Rappor.Prob_1Stays_1 {
			return fmt.Errorf("prob_0_becomes_1 should not be equal to prob_1_stays_1 (%f == %f)", c.Rappor.Prob_0Becomes_1, c.Rappor.Prob_1Stays_1)
		}
	case *config.EncodingConfig_BasicRappor:
		if c.BasicRappor.Prob_0Becomes_1 > c.BasicRappor.Prob_1Stays_1 {
			return fmt.Errorf("prob_0_becomes_1 should always be less than prob_1_stays_1 (%f > %f)", c.BasicRappor.Prob_0Becomes_1, c.BasicRappor.Prob_1Stays_1)
		}
		if c.BasicRappor.Prob_0Becomes_1 == c.BasicRappor.Prob_1Stays_1 {
			return fmt.Errorf("prob_0_becomes_1 should not be equal to prob_1_stays_1 (%f == %f)", c.BasicRappor.Prob_0Becomes_1, c.BasicRappor.Prob_1Stays_1)
		}
	}
	return nil
}
