// Copyright 2017 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COBALT_ANALYZER_REPORT_MASTER_REPORT_STREAM_H_
#define COBALT_ANALYZER_REPORT_MASTER_REPORT_STREAM_H_

#include <memory>
#include <streambuf>
#include <string>
#include <utility>

#include "analyzer/report_master/report_rows.h"
#include "analyzer/report_master/report_serializer.h"
#include "grpc++/grpc++.h"

namespace cobalt {
namespace analyzer {

class ReportStreambuf;

class ReportStream : public std::istream {
 public:
  explicit ReportStream(ReportSerializer* report_serializer,
                        ReportRowIterator* row_iterator,
                        size_t buffer_size = 1024 * 1024);

  virtual ~ReportStream();

  grpc::Status Start();

  grpc::Status status();

 private:
  static ReportStreambuf* InitBuffer(ReportSerializer* report_serializer,
                                     ReportRowIterator* row_iterator,
                                     size_t buffer_size);

  std::unique_ptr<ReportStreambuf> report_stream_buf_;
};

}  // namespace analyzer
}  // namespace cobalt
#endif  // COBALT_ANALYZER_REPORT_MASTER_REPORT_STREAM_H_
