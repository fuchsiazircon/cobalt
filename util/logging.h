#define LOG_METRIC(level, metric_id) LOG(level) << \
  "Logging Metric [" << (metric_id) << "] "

#define LOG_BOOL_METRIC(level, metric_id, value) \
  LOG_METRIC(level, metric_id) << "BoolValue [" << (value) << "] "

#define LOG_INT_METRIC(level, metric_id, value) \
  LOG_METRIC(level, metric_id) << "IntValue [" << (value) << "] "

#define LOG_STRING_METRIC(level, metric_id, value) \
  LOG_METRIC(level, metric_id) << "StrValue [" << (value) << "] "
