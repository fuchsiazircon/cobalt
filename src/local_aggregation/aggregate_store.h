
#ifndef COBALT_SRC_LOCAL_AGGREGATION_AGGREGATE_STORE_H_
#define COBALT_SRC_LOCAL_AGGREGATION_AGGREGATE_STORE_H_

#include <condition_variable>
#include <memory>
#include <string>
#include <thread>

#include "src/lib/util/clock.h"
#include "src/lib/util/consistent_proto_store.h"
#include "src/lib/util/protected_fields.h"
#include "src/logger/encoder.h"
#include "src/logger/event_record.h"
#include "src/logger/local_aggregation.pb.h"
#include "src/logger/observation_writer.h"
#include "src/logger/status.h"
#include "src/logging.h"
#include "src/pb/event.pb.h"
#include "src/pb/observation2.pb.h"
#include "src/registry/metric_definition.pb.h"
#include "src/registry/report_definition.pb.h"

namespace cobalt {
namespace logger {

class AggregateStore {
 public:
  AggregateStore(util::ConsistentProtoStore* local_aggregate_proto_store,
                 util::ConsistentProtoStore* obs_history_proto_store);

  // Populates a ReportAggregationKey proto message and then populates a string
  // with the base64 encoding of the serialized proto.
  static bool GetReportKey(uint32_t customer_id, uint32_t project_id, uint32_t metric_id,
                           uint32_t report_id, std::string* key);

  // Given a ProjectContext, MetricDefinition, and ReportDefinition and a pointer
  // to the LocalAggregateStore, checks whether a key with the same customer,
  // project, metric, and report ID already exists in the LocalAggregateStore. If
  // not, creates and inserts a new key and value. Returns kInvalidArguments if
  // creation of the key or value fails, and kOK otherwise. The caller should hold
  // the mutex protecting the LocalAggregateStore.
  Status MaybeInsertReportConfig(const std::string& key, const ProjectContext& project_context,
                                 const MetricDefinition& metric, const ReportDefinition& report);

  // Adds a numeric value to the LocalAggregateStore by adding |value| to the
  // current daily aggregate in the bucket indexed by |report_key|, |day_index|,
  // |component|, and |event_code|. This is a helper method called by
  // AddCountEvent and AddElapsedTimeEvent.
  Status UpdateNumericAggregate(const std::string& report_key, uint32_t day_index,
                                const std::string& component, uint64_t event_code, int64_t value);

  Status UpdateUniqueActives(const std::string& report_key, uint32_t day_index,
                             uint64_t event_code);

  uint32_t GetLastUsedDayIndex(const std::string& report_key,  uint64_t event_code,
                               OnDeviceAggregationWindow aggregation_window,
                               const std::string& component = "");  

  uint32_t SetLastUsedDayIndex(const std::string& report_key,  uint64_t event_code,
                               OnDeviceAggregationWindow aggregation_window,
                               const std::string& component, uint32_t day_index);

  uint32_t GetLastUsedReportParticipationDayIndex(const std::string& report_key);
  uint32_t SetLastUsedReportParticipationDayIndex(const std::string& report_key, uint32_t day_index);

 private:
  util::ConsistentProtoStore* local_aggregate_proto_store_;
  util::ConsistentProtoStore* obs_history_proto_store_;

  util::ProtectedFields<AggregateStoreFields> protected_aggregate_store_;
  // Not protected by a mutex. Should only be accessed by |worker_thread_|.
  AggregatedObservationHistoryStore obs_history_;
}

}  // namespace logger
}  // namespace cobalt