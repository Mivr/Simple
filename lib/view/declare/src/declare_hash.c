#include <string.h>

#include "lib/view/declare/src/declare_internal.h"
#include "mbedtls/sha256.h"

void declare_wire_hash(const unsigned char *wire, uint32_t bytes, unsigned char *hash) {
    static const unsigned char nothing[1] = {0};
    const unsigned char *input = wire == NULL ? nothing : wire;
    size_t length = wire == NULL ? 0 : bytes;
    if (hash == NULL) return;
    if (mbedtls_sha256(input, length, hash, 0) != 0) memset(hash, 0, DECLARE_HASH_BYTES);
}
