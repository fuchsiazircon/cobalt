#ifndef COBALT_LOGGER_TESTING_CONSTANTS_H_
#define COBALT_LOGGER_TESTING_CONSTANTS_H_

#include "logger/logger_test_utils.h"

// Generated from all_reports_test_registry.yaml
// Namespace: cobalt::logger::testing::all_report_types
#include "logger/test_registries/all_report_types_test_registry.h"
// Generated from mixed_time_zone_test_registry.yaml
// Namespace: cobalt::logger::testing::mixed_time_zone
#include "logger/test_registries/mixed_time_zone_test_registry.h"
// Generated from per_device_count_test_registry.yaml
// Namespace: cobalt::logger::testing::per_device_count
#include "logger/test_registries/per_device_count_test_registry.h"
// Generated from unique_actives_noise_free_test_registry.yaml
// Namespace: cobalt::logger::testing::unique_actives_noise_free
#include "logger/test_registries/unique_actives_noise_free_test_registry.h"
// Generated from unique_actives_test_registry.yaml
// Namespace: cobalt::logger::testing::unique_actives
#include "logger/test_registries/unique_actives_test_registry.h"

namespace cobalt {
namespace logger {
namespace testing {

// IDs of reports contained in test registries
const uint32_t kErrorCountsByCodeReportId = 3131160301;
const uint32_t kReadCacheHitCountsReportId = 2845948340;
const uint32_t kModuleLoadTime_AggregatedReportId = 643534882;
const uint32_t kModuleLoadTime_HistogramReportId = 1259152485;
const uint32_t kModuleLoadTime_RawDumpReportId = 916724603;
const uint32_t kLoginModuleFrameRate_AggregatedReportId = 1781938211;
const uint32_t kLoginModuleFrameRate_HistogramReportId = 81821186;
const uint32_t kLoginModuleFrameRate_RawDumpReportId = 1067664280;
const uint32_t kLedgerMemoryUsage_AggregatedReportId = 4291656504;
const uint32_t kLedgerMemoryUsage_HistogramReportId = 253462951;
const uint32_t kFileSystemWriteTimes_HistogramReportId = 1534862846;
const uint32_t kModuleDownloads_HeavyHittersReportId = 1447128111;
const uint32_t kModuleDownloads_WithThresholdReportId = 823581688;
const uint32_t kModuleInstalls_DetailedDataReportId = 1219786724;
const uint32_t kDeviceBoots_UniqueDevicesReportId = 131134909;
const uint32_t kFeaturesActive_UniqueDevicesReportId = 635837989;
const uint32_t kEventsOccurred_GlobalCountReportId = 1203991176;
const uint32_t kEventsOccurred_UniqueDevicesReportId = 1444372300;
const uint32_t kNetworkActivity_GlobalCountReportId = 1956746741;
const uint32_t kNetworkActivity_UniqueDevicesReportId = 2668029569;
const uint32_t kSettingsChanged_PerDeviceCountReportId = 2024497361;
const uint32_t kConnectionFailures_GlobalCountReportId = 2973951499;
const uint32_t kConnectionFailures_PerDeviceCountReportId = 1059892875;

// Constants specific to the registry defined in
// test_registries/all_report_types_test_registry.yaml
namespace all_report_types {

// MetricReportIds of the locally aggregated reports in this registry
const MetricReportId kDeviceBootsMetricReportId =
    MetricReportId(kDeviceBootsMetricId, kDeviceBoots_UniqueDevicesReportId);
const MetricReportId kFeaturesActiveMetricReportId = MetricReportId(
    kFeaturesActiveMetricId, kFeaturesActive_UniqueDevicesReportId);
const MetricReportId kEventsOccurredMetricReportId = MetricReportId(
    kEventsOccurredMetricId, kEventsOccurred_UniqueDevicesReportId);
const MetricReportId kSettingsChangedMetricReportId = MetricReportId(
    kSettingsChangedMetricId, kSettingsChanged_PerDeviceCountReportId);
const MetricReportId kConnectionFailuresMetricReportId = MetricReportId(
    kConnectionFailuresMetricId, kConnectionFailures_PerDeviceCountReportId);

// Expected parameters of the locally aggregated reports in this registry
const ExpectedAggregationParams kExpectedAggregationParams = {
    29,

    {kDeviceBootsMetricReportId, kFeaturesActiveMetricReportId,
     kEventsOccurredMetricReportId, kSettingsChangedMetricReportId,
     kConnectionFailuresMetricReportId},

    {{kDeviceBootsMetricReportId, 2},
     {kFeaturesActiveMetricReportId, 15},
     {kEventsOccurredMetricReportId, 10},
     {kSettingsChangedMetricReportId, 1},
     {kConnectionFailuresMetricReportId, 1}},

    {{kDeviceBootsMetricReportId, 2},
     {kFeaturesActiveMetricReportId, 5},
     {kEventsOccurredMetricReportId, 5}},

    {{kDeviceBootsMetricReportId, {1}},
     {kFeaturesActiveMetricReportId, {1, 7, 30}},
     {kEventsOccurredMetricReportId, {1, 7}},
     {kSettingsChangedMetricReportId, {7, 30}},
     {kConnectionFailuresMetricReportId, {1}}}};

}  // namespace all_report_types

// Constants specific to the registry defined in
// test_registries/mixed_time_zone_test_registry.yaml
namespace mixed_time_zone {

// MetricReportIds of the locally aggregated reports in this registry
const MetricReportId kDeviceBootsMetricReportId =
    MetricReportId(kDeviceBootsMetricId, kDeviceBoots_UniqueDevicesReportId);
const MetricReportId kFeaturesActiveMetricReportId = MetricReportId(
    kFeaturesActiveMetricId, kFeaturesActive_UniqueDevicesReportId);

// Expected parameters of the locally aggregated reports in this registry
const ExpectedAggregationParams kExpectedAggregationParams = {
    6,

    {kDeviceBootsMetricReportId, kFeaturesActiveMetricReportId},

    {{kDeviceBootsMetricReportId, 3}, {kFeaturesActiveMetricReportId, 3}},

    {{kDeviceBootsMetricReportId, 3}, {kFeaturesActiveMetricReportId, 3}},

    {{kDeviceBootsMetricReportId, {1}}, {kFeaturesActiveMetricReportId, {1}}}};

}  // namespace mixed_time_zone

// Constants specific to the registry defined in
// test_registries/per_device_count_test_registry.yaml
namespace per_device_count {

// MetricReportIds of the locally aggregated reports in this registry
const MetricReportId kSettingsChangedMetricReportId = MetricReportId(
    kSettingsChangedMetricId, kSettingsChanged_PerDeviceCountReportId);
const MetricReportId kConnectionFailuresMetricReportId = MetricReportId(
    kConnectionFailuresMetricId, kConnectionFailures_PerDeviceCountReportId);

// Expected parameters of the locally aggregated reports in this registry
const ExpectedAggregationParams kExpectedAggregationParams = {
    2,

    {kSettingsChangedMetricReportId, kConnectionFailuresMetricReportId},

    {{kSettingsChangedMetricReportId, 1},
     {kConnectionFailuresMetricReportId, 1}},

    {},

    {{kSettingsChangedMetricReportId, {7, 30}},
     {kConnectionFailuresMetricReportId, {1}}}};

}  // namespace per_device_count

// Constants specific to the registry defined in
// test_registries/unique_actives_test_registry.yaml
namespace unique_actives {

// MetricReportIds of the locally aggregated reports in this registry
const MetricReportId kDeviceBootsMetricReportId =
    MetricReportId(kDeviceBootsMetricId, kDeviceBoots_UniqueDevicesReportId);
const MetricReportId kFeaturesActiveMetricReportId = MetricReportId(
    kFeaturesActiveMetricId, kFeaturesActive_UniqueDevicesReportId);
const MetricReportId kNetworkActivityMetricReportId = MetricReportId(
    kNetworkActivityMetricId, kNetworkActivity_UniqueDevicesReportId);

// Expected parameters of the locally aggregated reports in this registry
const ExpectedAggregationParams kExpectedAggregationParams = {
    21,

    {kDeviceBootsMetricReportId, kFeaturesActiveMetricReportId,
     kNetworkActivityMetricReportId},

    {{kDeviceBootsMetricReportId, 2},
     {kFeaturesActiveMetricReportId, 10},
     {kNetworkActivityMetricReportId, 9}},

    {{kDeviceBootsMetricReportId, 2},
     {kFeaturesActiveMetricReportId, 5},
     {kNetworkActivityMetricReportId, 3}},

    {{kDeviceBootsMetricReportId, {1}},
     {kFeaturesActiveMetricReportId, {7, 30}},
     {kNetworkActivityMetricReportId, {1, 7, 30}}}};

}  // namespace unique_actives

// Constants specific to the registry defined in
// test_registries/unique_actives_noise_free_test_registry.yaml
namespace unique_actives_noise_free {

// MetricReportIds of the locally aggregated reports in this registry
const MetricReportId kDeviceBootsMetricReportId =
    MetricReportId(kDeviceBootsMetricId, kDeviceBoots_UniqueDevicesReportId);
const MetricReportId kFeaturesActiveMetricReportId = MetricReportId(
    kFeaturesActiveMetricId, kFeaturesActive_UniqueDevicesReportId);
const MetricReportId kEventsOccurredMetricReportId = MetricReportId(
    kEventsOccurredMetricId, kEventsOccurred_UniqueDevicesReportId);

// Expected parameters of the locally aggregated reports in this registry
const ExpectedAggregationParams kExpectedAggregationParams = {
    27,

    {kDeviceBootsMetricReportId, kFeaturesActiveMetricReportId,
     kEventsOccurredMetricReportId},

    {{kDeviceBootsMetricReportId, 2},
     {kFeaturesActiveMetricReportId, 15},
     {kEventsOccurredMetricReportId, 10}},

    {{kDeviceBootsMetricReportId, 2},
     {kFeaturesActiveMetricReportId, 5},
     {kEventsOccurredMetricReportId, 5}},

    {{kDeviceBootsMetricReportId, {1}},
     {kFeaturesActiveMetricReportId, {1, 7, 30}},
     {kEventsOccurredMetricReportId, {1, 7}}}};

}  // namespace unique_actives_noise_free

}  // namespace testing
}  // namespace logger
}  // namespace cobalt

#endif  // COBALT_LOGGER_TESTING_CONSTANTS_H_
