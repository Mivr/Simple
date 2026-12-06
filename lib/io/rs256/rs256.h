#ifndef RS256_H
#define RS256_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    RS256_MODULUS_MIN_BYTES = 256,
    RS256_MODULUS_MAX_BYTES = 512,
    RS256_EXPONENT_MAX_BYTES = 4,
    RS256_DIGEST_BYTES = 32,
    RS256_WORK_BYTES = 24576
};

typedef enum rs256_rc_t {
    RS256_OK = 0,
    RS256_E_ARG,
    RS256_E_KEY,
    RS256_E_LENGTH,
    RS256_E_BAD,
    RS256_E_MEMORY,
    RS256_E_CRYPTO
} rs256_rc_t;

typedef struct rs256_key_t {
    uint16_t n_len;
    uint8_t reserved[2];
    uint32_t e;
    uint8_t n[RS256_MODULUS_MAX_BYTES];
} rs256_key_t;

_Static_assert(sizeof(rs256_key_t) == 520, "an RS256 public key is 520 bytes");
_Static_assert(offsetof(rs256_key_t, e) == 4, "rs256_key_t has no implicit padding");
_Static_assert(offsetof(rs256_key_t, n) == 8, "rs256_key_t has no implicit padding");

rs256_rc_t rs256_key_set(rs256_key_t *key, const uint8_t *n, size_t n_len, const uint8_t *e, size_t e_len);

bool rs256_key_ok(const rs256_key_t *key);

rs256_rc_t rs256_verify(const rs256_key_t *key, const uint8_t *msg, size_t msg_len, const uint8_t *sig,
                        size_t sig_len, void *work, size_t work_cap, size_t *work_used);
#endif
