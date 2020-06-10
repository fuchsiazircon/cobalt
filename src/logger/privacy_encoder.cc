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
    case ReportDefinition::UNIQUE_DEVICE_COUNTS: {
      CB_ASSIGN_OR_RETURN(
          indices, PrepareIndexVectorForUniqueDeviceCount(observation, metric_def, report_def));
      break;
    }

    default:
      // TODO: Write a test for this case.
      return util::Status(util::UNIMPLEMENTED, "this is not yet implemented");
  }
  std::vector<uint64_t> indices_with_noise = AddNoise(indices, metric_def, report_def);

  return ObservationsFromIndices(indices_with_noise);
}

// TODO: Write a test for this function.
std::vector<Observation2> PrivacyEncoder::ObservationsFromIndices(
    const std::vector<uint64_t> &indices) {
  std::vector<Observation2> observations;
  for (uint64_t index : indices) {
    Observation2 observation;
    auto index_obs = observation.mutable_private_index_observation();
    index_obs->set_index(index);
    observations.push_back(observation);
  }
  return observations;
}

std::vector<uint64_t> PrivacyEncoder::AddNoise(const std::vector<uint64_t> &indices,
                                               const MetricDefinition &metric_def,
                                               const ReportDefinition &report_def) {
  // TODO: Implement something.
  return indices;
}

lib::statusor::StatusOr<std::vector<uint64_t>>
PrivacyEncoder::PrepareIndexVectorForUniqueDeviceCount(const Observation2 &observation,
                                                       const MetricDefinition &metric_def,
                                                       const ReportDefinition &report_def) {
  std::vector<uint64_t> occurred_indices;
  for (const auto &value : observation.integer().values()) {
    if (value.value() == 1) {
      std::vector<uint32_t> event_codes(value.event_codes().begin(), value.event_codes().end());
      CB_ASSIGN_OR_RETURN(auto index, EventVectorToIndex(event_codes, metric_def));
      occurred_indices.push_back(index);
    }
  }
  return occurred_indices;
}

}  // namespace cobalt::logger
