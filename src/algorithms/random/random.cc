#include "src/algorithms/random/random.h"

#include <openssl/rand.h>

namespace cobalt {

SecureRandomNumberGenerator::SecureRandomNumberGenerator() {
#if defined(__Fuchsia__)
  RAND_enable_fork_unsafe_buffering(-1);
#endif
}

SecureRandomNumberGenerator::result_type SecureRandomNumberGenerator::operator()() {
  SecureRandomNumberGenerator::result_type ret;
  RAND_bytes(reinterpret_cast<uint8_t*>(&ret), sizeof(SecureRandomNumberGenerator::result_type));
  return ret;
}

}  // namespace cobalt
