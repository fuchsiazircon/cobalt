add_library(metrics
            collector.cc
            collector.h
            metric.h
            metric.cc
            rolling_average_metric.h
            rolling_average_metric.cc)
target_link_libraries(metrics status)
