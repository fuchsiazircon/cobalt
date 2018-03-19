add_library(metrics
            metrics.cc)
target_link_libraries(metrics)
add_cobalt_dependencies(metrics)

# Build the tests
add_executable(client_tests
               metrics_test.cc)
target_link_libraries(client_tests metrics)
add_cobalt_test_dependencies(client_tests ${DIR_GTESTS})
