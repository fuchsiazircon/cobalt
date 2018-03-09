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
