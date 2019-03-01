#ifndef COBALT_UTIL_FILE_UTIL_H_
#define COBALT_UTIL_FILE_UTIL_H_

#include <string>

#include "third_party/statusor/statusor.h"

namespace cobalt {
namespace util {

statusor::StatusOr<std::string> ReadTextFile(const std::string& file_path);

}  // namespace util
}  // namespace cobalt
#endif  // COBALT_UTIL_FILE_UTIL_H_
