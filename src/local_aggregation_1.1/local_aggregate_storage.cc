// Copyright 2020 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/local_aggregation_1.1/local_aggregate_storage.h"

#include "absl/strings/numbers.h"
#include "absl/strings/str_join.h"
#include "absl/strings/str_split.h"
#include "src/logger/project_context_factory.h"
#include "src/logging.h"
#include "src/tracing.h"

namespace cobalt::local_aggregation {

namespace {

std::string MakeKey(uint32_t customer_id, uint32_t project_id, uint32_t metric_id) {
  return absl::StrCat(customer_id, "/", project_id, "/", metric_id);
}

std::tuple<uint32_t, uint32_t, uint32_t> ParseKey(const std::string &key) {
  std::vector<std::string> parts = absl::StrSplit(key, "/");
  CHECK(parts.size() == 3) << "Found too many parts in key `" << key << "`. Cannot parse";
  uint32_t customer;
  uint32_t project;
  uint32_t metric;
  CHECK(absl::SimpleAtoi(parts[0], &customer))
      << "Unable to parse key segment `" << parts[0] << "` as an integer";
  CHECK(absl::SimpleAtoi(parts[1], &project))
      << "Unable to parse key segment `" << parts[1] << "` as an integer";
  CHECK(absl::SimpleAtoi(parts[2], &metric))
      << "Unable to parse key segment `" << parts[2] << "` as an integer";

  return std::make_tuple(customer, project, metric);
}

}  // namespace

LocalAggregateStorage::LocalAggregateStorage(
    std::string base_directory, util::FileSystem *fs,
    const logger::ProjectContextFactory *global_project_context_factory)
    : base_directory_(std::move(base_directory)),
      fs_(fs),
      proto_store_(fs_),
      global_project_context_factory_(global_project_context_factory) {
  CHECK(global_project_context_factory_)
      << "No global_project_context_factory provided. Cannot initialize store!";

  env_ = fs_->MakeLevelDbEnvironment();
  leveldb::Options options;
  options.create_if_missing = true;
  options.env = env_.get();
  leveldb::DB *db = nullptr;
  leveldb::Status status = leveldb::DB::Open(options, base_directory_, &db);
  CHECK(status.ok()) << "Unable to open leveldb database " << status.ToString();
  db_.reset(db);

  DeleteOutdatedMetrics();
}

void LocalAggregateStorage::DeleteOutdatedMetrics() {
  // Iterate through database
  leveldb::Iterator *it = db_->NewIterator(leveldb::ReadOptions());

  std::vector<std::string> to_delete;
  for (it->SeekToFirst(); it->Valid(); it->Next()) {
    auto [customer_id, project_id, metric_id] = ParseKey(it->key().ToString());

    auto project_context =
        global_project_context_factory_->NewProjectContext(customer_id, project_id);

    if (!project_context) {
      LOG(WARNING) << "Found key for customer/project that is not present in the registry: ("
                   << customer_id << ", " << project_id << "): Deleting it.";
      to_delete.push_back(it->key().ToString());
      continue;
    }

    if (!project_context->GetMetric(metric_id)) {
      LOG(WARNING) << "Found key for metric that is not present in the registry: (" << customer_id
                   << ", " << project_id << ", " << metric_id << "): Deleting it.";
      to_delete.push_back(it->key().ToString());
      continue;
    }
  }

  if (!it->status().ok()) {
    LOG(WARNING) << "Encountered issues while iterating through the database: "
                 << it->status().ToString();
  }
  delete it;

  for (const auto &key : to_delete) {
    leveldb::Status s = db_->Delete(leveldb::WriteOptions(), key);
    if (!s.ok()) {
      LOG(WARNING) << "Failed to delete key `" << key << "` from database";
    }
  }
}

MetricAggregate *LocalAggregateStorage::GetMetricAggregate(const uint32_t customer_id,
                                                           const uint32_t project_id,
                                                           const uint32_t metric_id) {
  TRACE_DURATION("cobalt_core", "LocalAggregateStorage::GetMetricAggregate");

  // Check if the file has already been read
  auto tuple = std::make_tuple(customer_id, project_id, metric_id);
  auto aggregate = aggregates_.find(tuple);
  if (aggregate != aggregates_.end()) {
    return &aggregate->second;
  }

  // Try to read the file (if the customer_id/project_id/metric_id tuple actually exists in the
  // registry)
  auto ctx = global_project_context_factory_->NewProjectContext(customer_id, project_id);
  if (ctx) {
    if (ctx->GetMetric(metric_id)) {
      std::string value;
      leveldb::Status s =
          db_->Get(leveldb::ReadOptions(), MakeKey(customer_id, project_id, metric_id), &value);
      if (!s.ok() && !s.IsNotFound()) {
        LOG(WARNING) << "Failed to read aggregate: " << customer_id << "/" << project_id << "/"
                     << metric_id << " from database: " << s.ToString();
      }

      if (!aggregates_[tuple].ParseFromString(value)) {
        LOG(WARNING) << "Unable to parse aggregate from database";
        return nullptr;
      }

      return &aggregates_[tuple];
    }
  }

  return nullptr;
}

util::Status LocalAggregateStorage::SaveMetricAggregate(const uint32_t customer_id,
                                                        const uint32_t project_id,
                                                        const uint32_t metric_id) {
  TRACE_DURATION("cobalt_core", "LocalAggregateStorage::SaveMetricAggregate");
  auto aggregate = aggregates_.find(std::make_tuple(customer_id, project_id, metric_id));
  if (aggregate != aggregates_.end()) {
    leveldb::Status s =
        db_->Put(leveldb::WriteOptions(), MakeKey(customer_id, project_id, metric_id),
                 aggregate->second.SerializeAsString());

    if (!s.ok()) {
      return util::Status(util::StatusCode::INTERNAL,
                          absl::StrCat("Failed to write to database: ", s.ToString()));
    }

    return util::Status::OK;
  }
  return util::Status(util::StatusCode::NOT_FOUND, "No matching metric aggregate found");
}

}  // namespace cobalt::local_aggregation
