include_directories(AFTER ${CMAKE_BINARY_DIR}/include)

add_library(status
            status.cc)

add_library(statusor INTERFACE)
target_sources(statusor INTERFACE statusor.h)
target_link_libraries(statusor INTERFACE status)
	  	  
add_library(errors
  errors.cc)
target_link_libraries(errors status)

# TODO(pesk): debug link step for tink_cc_proto
add_library(validation
  validation.cc)
target_link_libraries(validation errors status tink_cc_proto)
