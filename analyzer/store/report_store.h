// Copyright 2017 The Fuchsia Authors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//    http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#ifndef COBALT_ANALYZER_STORE_REPORT_STORE_H_
#define COBALT_ANALYZER_STORE_REPORT_STORE_H_

#include <memory>
#include <string>
#include <vector>

#include "./report.pb.h"
#include "analyzer/store/data_store.h"

namespace cobalt {
namespace analyzer {
namespace store {

// A ReportStore is used for storing and retrieving Cobalt reports. A
// report is the final output of the Cobalt pipeline--the result of the privacy-
// preserving analysis.
//
// There are two categories of data managed by the report store and we
// think of these two categories as being stored in two tables named
// |Report Rows| and |Report Progress|.
//
// Report Rows: This table contains the actual data of the reports. A
// report is uniquely identified by a |ReportId| and consists of many
// |ReportPage|s each containing many |ReportRow|s. |ReportId|, |ReportPage|
// and |ReportRow| or protocol messages defined in report.proto. ReportRows
// are added to the Report Rows table via the AddReportRow() method and
// queried via the QueryNextReportPage() method.
//
// Report Progress: This table contains meta-data about a report while it is
// being generated. Since generating a report is a long-lasting operation and
// servers may crash during the operation, it is necessary to persist progress
// information about the report generation. The Report Progress table is also
// used for querying the list of previously generated reports.
class ReportStore {
 public:
  // Constructs a ReportStore that wraps an underlying data store.
  explicit ReportStore(std::shared_ptr<DataStore> store);

  // This method is invoked when a new report is started. It fills in the
  // |timestamp_millis| and |random| fields of |report_id| thereby forming a
  // new unique ReportId and then writes information into the Report Progress
  // table of the ReportStore to indicate that the report with that ID has been
  // started. This method is invoked by the ReportMaster to
  // just prior to asking a ReporGenerator to generate a report.
  Status StartNewReport(ReportId* report_id);

  // Writes information into the Report Progress table of the ReportStore to
  // indicate that the report with the given |report_id| was completed
  // successfully. The rows of the report are now available in the Report Rows
  // table of the ReportStore and may be queried via the QueryReport() method.
  // This method is invoked by the ReportMaster when a
  // ReportGenerator indicates it has finished generating a report.
  Status CompleteReport(const ReportId& report_id);

  // Writes information into the Report Progress table of the ReportStore to
  // indicate that the report with the given |report_id| has been canceled.
  // Any rows in the Report Rows table of the ReportStore are invalid and
  // should be ignored. This method is invoked by the ReportMaster when it
  // believes that a ReportGenerator has failed to complete the generation of
  // a report.
  Status CancelReport(const ReportId& report_id);

  // Adds a ReportRow and its ID to the Report Rows table of the ReportStore.
  // This method should be invoked only after StartNewReport has been invoked
  // and the ReportId is therefore complete. This method is invoked
  // repeatedly by a ReportGenerator in order to output the results of an
  // analysis.
  Status AddReportRow(const ReportId& report_id,
                      const ReportRow& report_row);


  // Queries the ReportStore for the next page of rows from a completed report.
  //
  // The |report_page| argument is used for both input and output. The intended
  // use is to iterate through all of the pages of a report by repeatedly
  // invoking this method, passing in a pointer to the same ReportPage instance
  // each time and allowing this method to update the fields of the ReportPage.
  //
  // This method interprets |report_page| as being the *previous*
  // page read and replaces it with the next page. The |report_page| should be
  // initialized with the ReportID of the report to be read, with
  // |first_row_index| set to 0, with |rows| set to empty, and with |this_page|
  // set to UINT32_MAX. The caller should iterate until the returned value
  // of the |rows| field is again empty.
  //
  // In more detail the fields of the |report_page| will be used as follows.
  //
  //   The |report_id| field is input only indicating which report to read. It
  //   should be set by the caller before requesting page 0 and not changed
  //   after that.
  //
  //   This method will increment the value of |this_page| each time it is
  //   invoked. |this_page| should be initialized to UINT32_MAX before
  //   requesting page 0 so that the first returned page will be marked as
  //   being page 0. Note that the value of |this_page| is for informational
  //   purposes only-- it is not used at all in the computation of which rows
  //   to read. See below for how it is determined which rows to read.
  //
  //   The |first_row_index| is interpreted on entry as the first row of the
  //   *previous* page of entries read. The first row to read for this page
  //   will be the value on entry of |first_row_index| plus the size of
  //   |rows|. That is, on entry this method will perform the operation
  //                  first_row_index += size(|rows|)
  //   and the new value of first_row_index will be the first row of the
  //   returned page. In order to request page 0 the caller should
  //   initialize |first_row_index| to 0 and |rows| to empty.
  //
  //   The |rows| field is interpreted on entry as the rows of the *previous*
  //   page of entries. In particular the size of the |rows| field is used
  //   to determine the first row to read for this page, as described above.
  //   This method will clear |rows| and then replace it with the rows of
  //   the returned page. In order to request page 0 the caller must initialize
  //   |rows| to be empty. The number of rows in the returned value of
  //   of |rows| is guaranteed to be positive except in the case where there
  //   are no more rows to read. Thus an empty value of |rows| returned is the
  //   only indication that the iteration through the pages should be stopped.
  //
  // The |max_rows| argument must be positive and indicates the maximum number
  // of rows that should be read and added to |report_page|. The actual number
  // of rows returned may be less but will never be zero unless there are
  // no more rows to read.
  //
  // The returned Status will be KOK on success or an error code otherwise.
  Status QueryNextReportPage(ReportPage* report_page, size_t max_rows);

  QueryReportIds(const ReportId& template);

 private:
  // The underlying data store.
  std::shared_ptr<DataStore> store_;
};

}  // namespace store
}  // namespace analyzer
}  // namespace cobalt

#endif  // COBALT_ANALYZER_STORE_REPORT_STORE_H_
