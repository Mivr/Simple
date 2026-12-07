#include "lib/io/rs256/rs256.h"

#include <string.h>

#include "mbedtls/platform.h"
#include "mbedtls/rsa.h"
#include "mbedtls/sha256.h"

enum { ARENA_ALIGN = 16, ARENA_HEADER = 16, MBEDTLS_HIGH_LEVEL_MASK = 0x7F80 };

typedef struct arena_t {
    uint8_t *base;
    size_t cap;
    size_t used;
    bool refused;
} arena_t;

static arena_t *current_arena;

static void arena_open(arena_t *arena, void *work, size_t work_cap) {
    size_t skew = (ARENA_ALIGN - (size_t)((uintptr_t)work % ARENA_ALIGN)) % ARENA_ALIGN;
    arena->base = work;
    arena->cap = work_cap;
    arena->used = skew < work_cap ? skew : work_cap;
    arena->refused = false;
}

static bool block_bytes(size_t count, size_t size, size_t *bytes) {
    size_t payload;
    if (__builtin_mul_overflow(count, size, &payload) ||
        __builtin_add_overflow(payload, ARENA_ALIGN - 1 + ARENA_HEADER, &payload)) {
        return false;
    }
    *bytes = payload / ARENA_ALIGN * ARENA_ALIGN;
    return true;
}

static void *arena_calloc(size_t count, size_t size) {
    arena_t *arena = current_arena;
    size_t bytes;
    uint8_t *block;
    if (arena == NULL) {
        return NULL;
    }
    if (!block_bytes(count, size, &bytes) || bytes > arena->cap - arena->used) {
        arena->refused = true;
        return NULL;
    }
    block = arena->base + arena->used;
    memset(block, 0, bytes);
    memcpy(block, &bytes, sizeof bytes);
    arena->used += bytes;
    return block + ARENA_HEADER;
}

static void arena_free(void *payload) {
    (void)payload;
}

static bool modulus_ok(const uint8_t *n, size_t n_len) {
    return n_len >= RS256_MODULUS_MIN_BYTES && n_len <= RS256_MODULUS_MAX_BYTES && n[0] != 0 &&
           (n[n_len - 1] & 1U) != 0;
}

static bool exponent_ok(uint32_t exponent) {
    return exponent >= 3 && (exponent & 1U) != 0;
}

static bool all_zero(const uint8_t *bytes, size_t len) {
    size_t index;
    for (index = 0; index < len; index++) {
        if (bytes[index] != 0) {
            return false;
        }
    }
    return true;
}

static uint32_t exponent_value(const uint8_t *e, size_t e_len) {
    uint32_t value = 0;
    size_t index;
    for (index = 0; index < e_len; index++) {
        value = value << 8 | e[index];
    }
    return value;
}

rs256_rc_t rs256_key_set(rs256_key_t *key, const uint8_t *n, size_t n_len, const uint8_t *e, size_t e_len) {
    uint32_t exponent;
    if (key == NULL || n == NULL || e == NULL) {
        return RS256_E_ARG;
    }
    if (!modulus_ok(n, n_len) || e_len < 1 || e_len > RS256_EXPONENT_MAX_BYTES || e[0] == 0) {
        return RS256_E_KEY;
    }
    exponent = exponent_value(e, e_len);
    if (!exponent_ok(exponent)) {
        return RS256_E_KEY;
    }
    memset(key, 0, sizeof *key);
    key->n_len = (uint16_t)n_len;
    key->e = exponent;
    memcpy(key->n, n, n_len);
    return RS256_OK;
}

bool rs256_key_ok(const rs256_key_t *key) {
    return key != NULL && modulus_ok(key->n, key->n_len) && exponent_ok(key->e) && key->reserved[0] == 0 &&
           key->reserved[1] == 0 && all_zero(key->n + key->n_len, RS256_MODULUS_MAX_BYTES - key->n_len);
}

static size_t exponent_bytes(uint32_t exponent, uint8_t out[RS256_EXPONENT_MAX_BYTES]) {
    size_t len = 0;
    int shift;
    for (shift = 24; shift >= 0; shift -= 8) {
        uint8_t byte = (uint8_t)(exponent >> shift);
        if (len > 0 || byte != 0) {
            out[len++] = byte;
        }
    }
    return len;
}

static rs256_rc_t verify_code(int ret) {
    unsigned magnitude = ret < 0 ? (unsigned)-ret : 0U;
    if (ret == 0) {
        return RS256_OK;
    }
    if (ret == MBEDTLS_ERR_RSA_VERIFY_FAILED || (magnitude & MBEDTLS_HIGH_LEVEL_MASK) ==
                                                     (unsigned)-MBEDTLS_ERR_RSA_PUBLIC_FAILED) {
        return RS256_E_BAD;
    }
    return RS256_E_CRYPTO;
}

static rs256_rc_t rsa_steps(mbedtls_rsa_context *rsa, const rs256_key_t *key, const uint8_t *digest,
                            const uint8_t *sig) {
    uint8_t exponent[RS256_EXPONENT_MAX_BYTES];
    size_t exponent_len = exponent_bytes(key->e, exponent);
    if (mbedtls_rsa_import_raw(rsa, key->n, key->n_len, NULL, 0, NULL, 0, NULL, 0, exponent, exponent_len) != 0 ||
        mbedtls_rsa_complete(rsa) != 0 || mbedtls_rsa_check_pubkey(rsa) != 0) {
        return RS256_E_KEY;
    }
    return verify_code(mbedtls_rsa_pkcs1_verify(rsa, MBEDTLS_MD_SHA256, RS256_DIGEST_BYTES, digest, sig));
}

static rs256_rc_t run_on_arena(arena_t *arena, const rs256_key_t *key, const uint8_t *digest, const uint8_t *sig) {
    mbedtls_rsa_context rsa;
    rs256_rc_t rc;
    current_arena = arena;
    if (mbedtls_platform_set_calloc_free(arena_calloc, arena_free) != 0) {
        current_arena = NULL;
        return RS256_E_CRYPTO;
    }
    mbedtls_rsa_init(&rsa);
    rc = rsa_steps(&rsa, key, digest, sig);
    mbedtls_rsa_free(&rsa);
    current_arena = NULL;
    return arena->refused ? RS256_E_MEMORY : rc;
}

static rs256_rc_t precheck(const rs256_key_t *key, const uint8_t *msg, size_t msg_len, const uint8_t *sig,
                           size_t sig_len, const void *work, size_t work_cap) {
    if (key == NULL || sig == NULL || (msg == NULL && msg_len > 0) || (work == NULL && work_cap > 0)) {
        return RS256_E_ARG;
    }
    if (!rs256_key_ok(key)) {
        return RS256_E_KEY;
    }
    return sig_len == key->n_len ? RS256_OK : RS256_E_LENGTH;
}

rs256_rc_t rs256_verify(const rs256_key_t *key, const uint8_t *msg, size_t msg_len, const uint8_t *sig,
                        size_t sig_len, void *work, size_t work_cap, size_t *work_used) {
    uint8_t digest[RS256_DIGEST_BYTES];
    arena_t arena;
    rs256_rc_t rc;
    if (work_used != NULL) {
        *work_used = 0;
    }
    rc = precheck(key, msg, msg_len, sig, sig_len, work, work_cap);
    if (rc != RS256_OK) {
        return rc;
    }
    if (mbedtls_sha256(msg, msg_len, digest, 0) != 0) {
        return RS256_E_CRYPTO;
    }
    arena_open(&arena, work, work_cap);
    rc = run_on_arena(&arena, key, digest, sig);
    if (work_used != NULL) {
        *work_used = arena.used;
    }
    return rc;
}
