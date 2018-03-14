// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

package config_validator

import (
	"config"
	"testing"
)

func makeEncodingConfig(basicRappor bool, prob_0_becomes_1, prob_1_stays_1 float32) *config.EncodingConfig {
	cfg := &config.EncodingConfig{
		CustomerId: 1,
		ProjectId:  1,
		Id:         1,
	}

	if basicRappor {
		cfg.Config = &config.EncodingConfig_BasicRappor{
			BasicRappor: &config.BasicRapporConfig{
				Prob_0Becomes_1: prob_0_becomes_1,
				Prob_1Stays_1:   prob_1_stays_1,
			},
		}
	} else {
		cfg.Config = &config.EncodingConfig_Rappor{
			Rappor: &config.RapporConfig{
				Prob_0Becomes_1: prob_0_becomes_1,
				Prob_1Stays_1:   prob_1_stays_1,
			},
		}
	}

	return cfg
}

func TestCatchesInvalidRapporConfigs(t *testing.T) {
	tests := []struct {
		name        string
		config      *config.EncodingConfig
		expectError bool
	}{
		{
			name:        "Basic RAPPOR q > p",
			config:      makeEncodingConfig(true, 0.4, 0.5),
			expectError: false,
		},
		{
			name:        "Basic RAPPOR q < p",
			config:      makeEncodingConfig(true, 0.5, 0.4),
			expectError: true,
		},
		{
			name:        "Basic RAPPOR q == p",
			config:      makeEncodingConfig(true, 0.5, 0.5),
			expectError: true,
		},
		{
			name:        "RAPPOR q > p",
			config:      makeEncodingConfig(false, 0.4, 0.5),
			expectError: false,
		},
		{
			name:        "RAPPOR q < p",
			config:      makeEncodingConfig(false, 0.5, 0.4),
			expectError: true,
		},
		{
			name:        "RAPPOR q == p",
			config:      makeEncodingConfig(false, 0.5, 0.5),
			expectError: true,
		},
	}

	for _, tt := range tests {
		config := &config.CobaltConfig{
			EncodingConfigs: []*config.EncodingConfig{tt.config},
		}

		err := validateConfiguredEncodings(config)
		if err == nil && tt.expectError {
			t.Error(tt.name, "expected error but saw none")
		}

		if err != nil && !tt.expectError {
			t.Error(tt.name, "expected no error but saw", err)
		}
	}
}

// Tests that we catch non-unique encoding ids.
func TestValidateUniqueEncodingIds(t *testing.T) {
	config := &config.CobaltConfig{
		EncodingConfigs: []*config.EncodingConfig{
			&config.EncodingConfig{
				CustomerId: 1,
				ProjectId:  1,
				Id:         1,
			},
			&config.EncodingConfig{
				CustomerId: 1,
				ProjectId:  1,
				Id:         1,
			},
		},
	}

	if err := validateConfiguredEncodings(config); err == nil {
		t.Error("Accepted non-unique encoding id.")
	}
}
