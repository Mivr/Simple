/* HMAC-SHA256 over mbedTLS SHA-256 (RFC 2104). No allocation, no mutable static data; every context is on the stack. */
#include "lib/fmt/hmac/hmac.h"

#include <string.h>

#include "mbedtls/platform_util.h"
#include "mbedtls/sha256.h"

enum {
    SHA256_BLOCK_BYTES = 64,
    SHA256_DIGEST_BYTES = 32,
    INNER_PAD_BYTE = 0x36,
    OUTER_PAD_BYTE = 0x5C,
    HEX_DIGITS_PER_BYTE = 2,
    HEX_BASE = 16,
    HEX_LETTER_VALUE_FIRST = 10,
    DIGEST_HEX_LENGTH = HEX_DIGITS_PER_BYTE * SHA256_DIGEST_BYTES
};

/* SHA-256 of a[0..an) || b[0..bn) into out[0..32). True on success. A zero length is never read. */
static bool sha256_cat(const uint8_t *a, size_t an, const uint8_t *b, size_t bn, uint8_t out[SHA256_DIGEST_BYTES]) {
    mbedtls_sha256_context ctx;
    mbedtls_sha256_init(&ctx);
    int rc = mbedtls_sha256_starts(&ctx, 0);
    if (rc == 0) {
        rc = mbedtls_sha256_update(&ctx, a, an);
    }
    if (rc == 0) {
        rc = mbedtls_sha256_update(&ctx, b, bn);
    }
    if (rc == 0) {
        rc = mbedtls_sha256_finish(&ctx, out);
    }
    mbedtls_sha256_free(&ctx);
    return rc == 0;
}

/* The RFC 2104 key block K0 into k0, which is all zero on entry: the key, or its digest when it is longer than the
 * 64-byte block; the zero bytes after it are the padding. */
static bool key_block(const uint8_t *key, size_t kl, uint8_t k0[SHA256_BLOCK_BYTES]) {
    if (kl > SHA256_BLOCK_BYTES) {
        return mbedtls_sha256(key, kl, k0, 0) == 0;
    }
    for (size_t i = 0; i < kl; i++) {
        k0[i] = key[i];
    }
    return true;
}

static void xor_pad(const uint8_t k0[SHA256_BLOCK_BYTES], uint8_t v, uint8_t pad[SHA256_BLOCK_BYTES]) {
    for (size_t i = 0; i < SHA256_BLOCK_BYTES; i++) {
        pad[i] = (uint8_t)(k0[i] ^ v);
    }
}

bool hmac_sha256(const uint8_t *key, size_t kl, const uint8_t *msg, size_t ml, uint8_t out[SHA256_DIGEST_BYTES]) {
    if (out == NULL || (key == NULL && kl > 0) || (msg == NULL && ml > 0)) {
        return false;
    }
    uint8_t k0[SHA256_BLOCK_BYTES];
    uint8_t pad[SHA256_BLOCK_BYTES];
    uint8_t inner[SHA256_DIGEST_BYTES];
    memset(k0, 0, sizeof k0);
    bool ok = key_block(key, kl, k0);
    if (ok) {
        xor_pad(k0, INNER_PAD_BYTE, pad);
        ok = sha256_cat(pad, sizeof pad, msg, ml, inner);
    }
    if (ok) {
        xor_pad(k0, OUTER_PAD_BYTE, pad);
        ok = sha256_cat(pad, sizeof pad, inner, sizeof inner, out);
    }
    mbedtls_platform_zeroize(k0, sizeof k0);
    mbedtls_platform_zeroize(pad, sizeof pad);
    mbedtls_platform_zeroize(inner, sizeof inner);
    return ok;
}

bool hmac_sha256_verify(const uint8_t *key, size_t kl, const uint8_t *msg, size_t ml, const uint8_t *tag, size_t tl) {
    uint8_t mac[SHA256_DIGEST_BYTES];
    bool ok = tag != NULL && tl == SHA256_DIGEST_BYTES && hmac_sha256(key, kl, msg, ml, mac);
    uint8_t diff = 0;
    for (size_t i = 0; ok && i < SHA256_DIGEST_BYTES; i++) {
        diff |= (uint8_t)(mac[i] ^ tag[i]);
    }
    mbedtls_platform_zeroize(mac, sizeof mac);
    return ok && diff == 0;
}

/* The value of one hex digit, or -1 when c is not one. */
static int nibble(char c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + HEX_LETTER_VALUE_FIRST;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + HEX_LETTER_VALUE_FIRST;
    }
    return -1;
}

bool hmac_hex_decode(const char *hex, size_t n, uint8_t out[SHA256_DIGEST_BYTES]) {
    if (hex == NULL || out == NULL || n != DIGEST_HEX_LENGTH) {
        return false;
    }
    uint8_t bytes[SHA256_DIGEST_BYTES];
    for (size_t i = 0; i < SHA256_DIGEST_BYTES; i++) {
        int hi = nibble(hex[HEX_DIGITS_PER_BYTE * i]);
        int lo = nibble(hex[HEX_DIGITS_PER_BYTE * i + 1]);
        if (hi < 0 || lo < 0) {
            mbedtls_platform_zeroize(bytes, sizeof bytes);
            return false;
        }
        bytes[i] = (uint8_t)(hi * HEX_BASE + lo);
    }
    memcpy(out, bytes, sizeof bytes);
    mbedtls_platform_zeroize(bytes, sizeof bytes);
    return true;
}
