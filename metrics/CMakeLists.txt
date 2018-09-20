add_library(metrics
            collector.cc
            collector.h
            metric.h
            metric.cc)
target_link_libraries(metrics status)
