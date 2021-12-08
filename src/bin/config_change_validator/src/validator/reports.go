// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

package validator

import (
	"config"
	"fmt"
)

func CompareReports(oldReport, newReport *config.ReportDefinition, ignoreCompatChecks bool) error {
	if oldReport.SystemProfileSelection == config.SystemProfileSelectionPolicy_REPORT_ALL {
		if newReport.SystemProfileSelection == config.SystemProfileSelectionPolicy_SELECT_LAST || newReport.SystemProfileSelection == config.SystemProfileSelectionPolicy_SELECT_FIRST {
			if !ignoreCompatChecks {
				return fmt.Errorf("Switching from REPORT_ALL to SELECT_* system_profile_selection is not well supported.")
			}
		}
	}

  if newReport.ReportType == config.ReportDefinition_UNIQUE_DEVICE_COUNTS {
    if newReport.LocalAggregationProcedure == config.ReportDefinition_AT_LEAST_ONCE || newReport.LocalAggregationProcedure == config.ReportDefinition_SELECT_FIRST {
      if oldReport.SystemProfileSelection == config.SystemProfileSelectionPolicy_SELECT_LAST || oldReport.SystemProfileSelection == config.SystemProfileSelectionPolicy_SELECT_DEFAULT {
        if newReport.SystemProfileSelection == config.SystemProfileSelectionPolicy_SELECT_FIRST || newReport.SystemProfileSelection == config.SystemProfileSelectionPolicy_REPORT_ALL {
          if !ignoreCompatChecks {
            return fmt.Errorf("Switching to a SELECT_FIRST or REPORT_ALL system_profile_selection will result in data loss.")
          }
        }
      }
      if oldReport.SystemProfileSelection == config.SystemProfileSelectionPolicy_SELECT_FIRST || oldReport.SystemProfileSelection == config.SystemProfileSelectionPolicy_REPORT_ALL {
        if newReport.SystemProfileSelection == config.SystemProfileSelectionPolicy_SELECT_LAST || newReport.SystemProfileSelection == config.SystemProfileSelectionPolicy_SELECT_DEFAULT {
          if !ignoreCompatChecks {
            return fmt.Errorf("Switching from a SELECT_FIRST or REPORT_ALL system_profile_selection will result in data loss.")
          }
        }
      }
    }
	}

	return nil
}
