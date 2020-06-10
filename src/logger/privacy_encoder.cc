#include "src/logger/privacy_encoder.h"

#include "src/lib/statusor/status_macros.h"
#include "src/logger/event_vector_index.h"

namespace cobalt::logger {

lib::statusor::StatusOr<std::vector<Observation2>> PrivacyEncoder::MakePrivateObservations(
    const Observation2 &observation, const MetricDefinition &metric_def,
    const ReportDefinition &report_def) {
  // Check that the report has a nontrivial privacy level and return if not.
  if (report_def.privacy_level() == ReportDefinition::NO_ADDED_PRIVACY) {
    return util::Status(util::INVALID_ARGUMENT, "report has no added privacy.");
  }

  // TODO: Switch statement to dispatch observations to correct PrepareIndexVector.
  std::vector<uint64_t> indices;
  switch (report_def.report_type()) {
    case ReportDefinition::UNIQUE_DEVICE_COUNTS:
      CB_ASSIGN_OR_RETURN(
          indices, PrepareIndexVectorForUniqueDeviceCount(observation, metric_def, report_def));
      break;
  }
  std::vector<Observation2> observations;
  // TODO: Add an index observation type.
  // TODO: Copy indices in the observation type.

  //  std::vector<uint64_t> noisy_ones = AddNoise(ones);

  // Put noisy_ones in one or more observations.

  return observations;
}

lib::statusor::StatusOr<std::vector<uint64_t>>
PrivacyEncoder::PrepareIndexVectorForUniqueDeviceCount(const Observation2 &observation,
                                                       const MetricDefinition &metric_def,
                                                       const ReportDefinition &report_def) {
  std::vector<uint64_t> occurred_indices;
  for (auto value : observation.integer().values()) {
    if (value.value() == 1) {
      std::vector<uint32_t> event_codes(value.event_codes().begin(), value.event_codes().end());
      CB_ASSIGN_OR_RETURN(auto index, EventVectorToIndex(event_codes, metric_def));
      occurred_indices.push_back(index);
    }
  }
  return occurred_indices;
}

}  // namespace cobalt::logger
