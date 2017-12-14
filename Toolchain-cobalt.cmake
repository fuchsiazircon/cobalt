SET(CMAKE_SYSTEM_NAME Linux)

set(CMAKE_C_COMPILER "clang")
set(CMAKE_CXX_COMPILER "clang++")

SET(CMAKE_FIND_ROOT_PATH  ${CMAKE_SOURCE_DIR}/sysroot)

# Look for programs in sysroot first and then on the host machine.
# TODO(rudominer) It would be better if we only looked in sysroot but this
# fails. At least one binary, 'ar', the archiver, is not found in our sysroot.
SET(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM BOTH)
# Look for libraries and includes only in sysroot.
SET(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
SET(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)

set(CMAKE_SYSROOT=${CMAKE_SOURCE_DIR}/sysroot)
