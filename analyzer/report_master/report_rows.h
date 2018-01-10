// Copyright 2018 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_ANALYZER_REPORT_MASTER_REPORT_ROWS_H_
#define COBALT_ANALYZER_REPORT_MASTER_REPORT_ROWS_H_

#include <vector>

#include "analyzer/store/report_store.h"
#include "grpc++/grpc++.h"

namespace cobalt {
namespace analyzer {

// An interface for iterating over the rows of a report.
class ReportRowIterator {
 public:
  virtual ~ReportRowIterator() = default;

  // Resets the iterator to the beginning.
  // Returns OK on success or an error status.
  virtual grpc::Status Reset() = 0;

  // Fetches the next row.
  // Returns:
  // - OK if |*row| has been updated to point to the next row.
  // - NOT_FOUND if the iteration is complete and there are no more rows to
  //   return. In this case the state of |*row| is undefined.
  // - INVALID_ARGUMENT if |row| is NULL.
  // - Some other status if any other error occurs.
  //
  // If OK is returned then |*row| is valid only until NextRow() is invoked
  // again, or this object is destroyed. If the caller wishes to access the
  // returned ReportRow after that then it must be copied.
  virtual grpc::Status NextRow(const ReportRow** row) = 0;

  // Returns whether or not the iterator has more rows to return.
  virtual bool HasMoreRows() = 0;
};

// An implementation of ReportRowIterator that wraps a vector.
class ReportRowVectorIterator : public ReportRowIterator {
 public:
  // Constructs a ReportRowVectorIterator that wraps the given vector.
  // Does not take ownership of |rows|.
  explicit ReportRowVectorIterator(const std::vector<ReportRow>* rows);

  // Constructs a ReportRowVectorIterator that wraps the given vector.
  explicit ReportRowVectorIterator(std::vector<ReportRow> rows);

  virtual ~ReportRowVectorIterator() = default;

  grpc::Status Reset() override;

  grpc::Status NextRow(const ReportRow** row) override;

  bool HasMoreRows() override;

 private:
  // Depending on which constructor was used this object may or may not
  // own the underlying vector. This member may or may not have been initialized
  // and the pointer |rows_| may or may not point to this vector. This member
  // should not be accssed directory, instead always use |rows_|.
  const std::vector<ReportRow> owned_rows_;

  const std::vector<ReportRow>* rows_;  // not owned
  std::vector<ReportRow>::const_iterator pos_;
};

class RawDumpReportRowIterator : public ReportRowIterator {
 public:
  RawDumpReportRowIterator(uint32_t customer_id, uint32_t project_id,
                           uint32_t metric_id, uint32_t start_day_index,
                           uint32_t end_day_index,
                           std::vector<std::string> parts,
                           bool include_system_profiles);

  virtual ~RawDumpReportRowIterator() = default;

  grpc::Status Reset() override;

  grpc::Status NextRow(const ReportRow** row) override;

  bool HasMoreRows() override;

 private:
  uint32_t customer_id_;
  uint32_t project_id_;
  uint32_t metric_id_;
  uint32_t start_day_index_;
  uint32_t end_day_index_;
  std::vector<std::string> parts_;
  bool include_system_profiles_;
  std::unique_ptr<QueryResponse> query_response_;
  size_t result_index_;
  bool eof_;
  ReportRow next_row_;
  std::shared_ptr<ObservationStore> observation_store_;
};

}  // namespace analyzer
}  // namespace cobalt

#endif  // COBALT_ANALYZER_REPORT_MASTER_REPORT_ROWS_H_
