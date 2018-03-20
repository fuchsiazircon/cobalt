add_library(validator validator.cc encodings.cc rappor/valid_rappor_config.cc
  util/statusor.cc util/status_macros.cc)
add_cobalt_dependencies(validator)

add_executable(validation_tests
  rappor/valid_rappor_config_test.cc)
target_link_libraries(validation_tests validator)
add_cobalt_test_dependencies(validation_tests ${DIR_GTESTS})
