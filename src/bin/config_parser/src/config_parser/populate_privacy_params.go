package config_parser

import (
	"config"
	"flag"
	"privacy_encoding_params"
)

var privacyEncodingParamsFile = flag.String("privacy_encoding_params_file", "", "File containing precomputed privacy encoding parameters.")

func PopulatePrivacyParams(configs []ProjectConfig) error {
	calc, err := privacy_encoding_params.NewPrivacyEncodingParamsCalculator(*privacyEncodingParamsFile)
	if err != nil {
		return err
	}

	for _, c := range configs {
		if err := populateParamsForConfig(calc, &c); err != nil {
			return err
		}
	}

	return nil
}

func populateParamsForConfig(calc *privacy_encoding_params.PrivacyEncodingParamsCalculator, c *ProjectConfig) error {
	for _, metric := range c.ProjectConfig.MetricDefinitions {
		if !Cobalt11MetricTypesSet[metric.MetricType] {
			continue
		}
		for _, report := range metric.Reports {
			if !Cobalt11ReportTypesSet[report.ReportType] {
				continue
			}

			err := populateParamsForReport(calc, metric, report)
			if err != nil {
				return err
			}
		}
	}
	return nil
}

func populateParamsForReport(calc *privacy_encoding_params.PrivacyEncodingParamsCalculator, metric *config.MetricDefinition, report *config.ReportDefinition) (err error) {
	if report.PrivacyLevel <= config.ReportDefinition_NO_ADDED_PRIVACY {
		return nil
	}

	params, err := calc.GetPrivacyEncodingParamsForReport(metric, report)
	if err != nil {
		return err
	}

	report.ProbBitFlip = params.ProbBitFlip
	report.NumIndexPoints = params.NumIndexPoints

	return nil
}
