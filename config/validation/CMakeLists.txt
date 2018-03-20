add_library(validator validator.cc encodings.cc rappor/valid_rappor_config.cc)
add_cobalt_dependencies(validator)
target_link_libraries(validator tensorflow_statusor)

add_executable(validation_tests
  rappor/valid_rappor_config_test.cc)
target_link_libraries(validation_tests validator)
add_cobalt_test_dependencies(validation_tests ${DIR_GTESTS})
