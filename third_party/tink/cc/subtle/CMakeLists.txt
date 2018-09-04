include_directories(AFTER ${CMAKE_BINARY_DIR}/include)

add_library(common_enums
  common_enums.cc)

add_library(ind_cpa_cipher INTERFACE)
target_sources(ind_cpa_cipher INTERFACE ind_cpa_cipher.h)
target_link_libraries(ind_cpa_cipher INTERFACE statusor)

