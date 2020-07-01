#include "src/algorithms/random/random.h"

#include <openssl/rand.h>

namespace cobalt {
SecureRandomNumberGenerator::result_type SecureRandomNumberGenerator::operator()() {
  // TODO(azani): Switch to using an SPRNG.
  uint32_t x;
  RAND_bytes(reinterpret_cast<uint8_t*>(&x), sizeof(x));
  return x;
}

}  // namespace cobalt
