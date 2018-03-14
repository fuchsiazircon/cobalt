// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

package config_validator

import (
	"config"
	"testing"
)

func TestCatchesInvalidBasicRapporConfigs(t *testing.T) {
	tests := []struct {
		name        string
		config      *config.BasicRapporConfig
		expectError bool
	}{
		{
			name: "q > p",
			config: &config.BasicRapporConfig{
				Prob_0Becomes_1: 0.4,
				Prob_1Stays_1:   0.5,
			},
			expectError: false,
		},
		{
			name: "q < p",
			config: &config.BasicRapporConfig{
				Prob_0Becomes_1: 0.5,
				Prob_1Stays_1:   0.4,
			},
			expectError: true,
		},
		{
			name: "q == p",
			config: &config.BasicRapporConfig{
				Prob_0Becomes_1: 0.5,
				Prob_1Stays_1:   0.5,
			},
			expectError: true,
		},
	}

	for _, tt := range tests {
		config := &config.CobaltConfig{
			EncodingConfigs: []*config.EncodingConfig{
				&config.EncodingConfig{
					CustomerId: 1,
					ProjectId:  1,
					Id:         1,
					Config: &config.EncodingConfig_BasicRappor{
						BasicRappor: tt.config,
					},
				},
			},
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
func TestCatchesInvalidRapporConfigs(t *testing.T) {
	tests := []struct {
		name        string
		config      *config.RapporConfig
		expectError bool
	}{
		{
			name: "q > p",
			config: &config.RapporConfig{
				Prob_0Becomes_1: 0.4,
				Prob_1Stays_1:   0.5,
			},
			expectError: false,
		},
		{
			name: "q < p",
			config: &config.RapporConfig{
				Prob_0Becomes_1: 0.5,
				Prob_1Stays_1:   0.4,
			},
			expectError: true,
		},
		{
			name: "q == p",
			config: &config.RapporConfig{
				Prob_0Becomes_1: 0.5,
				Prob_1Stays_1:   0.5,
			},
			expectError: true,
		},
	}

	for _, tt := range tests {
		config := &config.CobaltConfig{
			EncodingConfigs: []*config.EncodingConfig{
				&config.EncodingConfig{
					CustomerId: 1,
					ProjectId:  1,
					Id:         1,
					Config: &config.EncodingConfig_Rappor{
						Rappor: tt.config,
					},
				},
			},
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
