/* Tests for hmac.h (T538c): the stack probe. After hmac_sha256, hmac_sha256_verify and hmac_hex_decode have returned, a chain of
 * functions called at the same depth, each with a 448-byte volatile local array (below the 512-byte frame limit), reads the stack
 * the call used. None of the bytes that held key material may still be there: no 16-byte run of the key block, of the inner pad, of
 * the outer pad or of the inner digest; of the MAC; of the decoded hex bytes. Before each call the same stack is scrubbed with zeros,
 * and a control shows that the probe does find bytes that a function leaves behind. Under the sanitizer build the fake stack of AddressSanitizer is switched off for this binary, so that frames are on the real stack.
 * Public header, plus mbedTLS SHA-256 to derive
 * the inner digest the test looks for. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/hmac/hmac.h"
#include "mbedtls/sha256.h"

enum { PROBE_BYTES = 384, RUN = 16, SHORT_KEY = 40, LONG_KEY = 80, MSG_LEN = 30 };

static const char JEFE_HEX[] = "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843";

static uint8_t KEY[LONG_KEY];
static uint8_t MSG[MSG_LEN];
static uint8_t TAG[32];
static uint8_t BLOCK[64 + MSG_LEN];
static uint8_t DIGEST[32];
static uint8_t NEEDLE[RUN];
static mbedtls_sha256_context SHA;

const char *__asan_default_options(void);

const char *__asan_default_options(void) {
    return "detect_stack_use_after_return=0";
}

static bool area_holds(const volatile uint8_t *area, const uint8_t *needle, size_t length) {
    for (size_t index = 0; index + length <= PROBE_BYTES; index++) {
        size_t matched = 0;
        while (matched < length && area[index + matched] == needle[matched]) {
            matched++;
        }
        if (matched == length) {
            return true;
        }
    }
    return false;
}

static void area_fill(volatile uint8_t *area, uint8_t value) {
    for (size_t index = 0; index < PROBE_BYTES; index++) {
        area[index] = value;
    }
}

static bool use_area(volatile uint8_t *area, const uint8_t *needle, size_t length) {
    if (length == 0) {
        area_fill(area, 0);
        return false;
    }
    return area_holds(area, needle, length);
}

static bool probe_fourth(const uint8_t *needle, size_t length) {
    volatile uint8_t area[PROBE_BYTES];
    return use_area(area, needle, length);
}

static bool (*volatile g_probe_fourth)(const uint8_t *needle, size_t length) = probe_fourth;

static bool probe_third(const uint8_t *needle, size_t length) {
    volatile uint8_t area[PROBE_BYTES];
    bool deeper = g_probe_fourth(needle, length);
    return use_area(area, needle, length) || deeper;
}

static bool (*volatile g_probe_third)(const uint8_t *needle, size_t length) = probe_third;

static bool probe_second(const uint8_t *needle, size_t length) {
    volatile uint8_t area[PROBE_BYTES];
    bool deeper = g_probe_third(needle, length);
    return use_area(area, needle, length) || deeper;
}

static bool (*volatile g_probe_second)(const uint8_t *needle, size_t length) = probe_second;

static bool probe_first(const uint8_t *needle, size_t length) {
    volatile uint8_t area[PROBE_BYTES];
    bool deeper = g_probe_second(needle, length);
    return use_area(area, needle, length) || deeper;
}

static bool (*volatile g_probe)(const uint8_t *needle, size_t length) = probe_first;

static void plant_bytes(const uint8_t *needle, size_t length) {
    volatile uint8_t area[PROBE_BYTES];
    area_fill(area, 0);
    for (size_t index = 0; index < length; index++) {
        area[PROBE_BYTES / 2 + index] = needle[index];
    }
}

static void (*volatile g_plant)(const uint8_t *needle, size_t length) = plant_bytes;

static void scrub(void) {
    (void)g_probe(NEEDLE, 0);
}

static void fill_bytes(uint8_t *bytes, size_t length, unsigned seed) {
    for (size_t i = 0; i < length; i++) {
        bytes[i] = (uint8_t)(seed * 31u + i * 7u + (i >> 3) * 13u + 1u);
    }
}

static void sha256_of(const uint8_t *bytes, size_t length) {
    mbedtls_sha256_init(&SHA);
    (void)mbedtls_sha256_starts(&SHA, 0);
    (void)mbedtls_sha256_update(&SHA, bytes, length);
    (void)mbedtls_sha256_finish(&SHA, DIGEST);
    mbedtls_sha256_free(&SHA);
}

static void xor_into(uint8_t *block, const uint8_t *key_block, uint8_t value) {
    for (size_t i = 0; i < 64; i++) {
        block[i] = (uint8_t)(key_block[i] ^ value);
    }
}

static void key_block_of(size_t key_length, uint8_t key_block[64]) {
    memset(key_block, 0, 64);
    if (key_length > 64) {
        sha256_of(KEY, key_length);
        memcpy(key_block, DIGEST, 32);
    } else {
        memcpy(key_block, KEY, key_length);
    }
}

static bool hmac_leaves(size_t key_length, const uint8_t *needle_source) {
    scrub();
    if (!hmac_sha256(KEY, key_length, MSG, MSG_LEN, TAG)) {
        return true;
    }
    memcpy(NEEDLE, needle_source, RUN);
    return g_probe(NEEDLE, RUN);
}

static void check_no_run_of_hmac(ctest_t *t, size_t key_length) {
    static uint8_t key_block[64];
    static uint8_t inner_pad[64];
    static uint8_t outer_pad[64];
    static uint8_t inner_digest[32];
    fill_bytes(KEY, key_length, 3);
    fill_bytes(MSG, MSG_LEN, 5);
    key_block_of(key_length, key_block);
    xor_into(inner_pad, key_block, 0x36);
    xor_into(outer_pad, key_block, 0x5c);
    memcpy(BLOCK, inner_pad, 64);
    memcpy(BLOCK + 64, MSG, MSG_LEN);
    sha256_of(BLOCK, sizeof BLOCK);
    memcpy(inner_digest, DIGEST, 32);
    CHECK(t, !hmac_leaves(key_length, key_block));
    CHECK(t, !hmac_leaves(key_length, inner_pad));
    CHECK(t, !hmac_leaves(key_length, outer_pad));
    CHECK(t, !hmac_leaves(key_length, inner_digest));
}

static void t_the_probe_finds_bytes_a_function_leaves_behind(ctest_t *t) {
    fill_bytes(NEEDLE, RUN, 9);
    scrub();
    CHECK(t, !g_probe(NEEDLE, RUN));
    g_plant(NEEDLE, RUN);
    CHECK(t, g_probe(NEEDLE, RUN));
    scrub();
    CHECK(t, !g_probe(NEEDLE, RUN));
}

static void t_hmac_sha256_leaves_no_key_block_pad_or_digest_of_a_short_key(ctest_t *t) {
    check_no_run_of_hmac(t, SHORT_KEY);
}

static void t_hmac_sha256_leaves_no_key_block_pad_or_digest_of_a_long_key(ctest_t *t) {
    check_no_run_of_hmac(t, LONG_KEY);
}

static bool verify_leaves(const uint8_t *tag, size_t tag_length, const uint8_t *mac) {
    scrub();
    if (hmac_sha256_verify(KEY, SHORT_KEY, MSG, MSG_LEN, tag, tag_length) != (tag_length == 32 && tag == mac)) {
        return true;
    }
    memcpy(NEEDLE, mac, RUN);
    return g_probe(NEEDLE, RUN);
}

static void t_hmac_sha256_verify_leaves_no_mac(ctest_t *t) {
    static uint8_t mac[32];
    static uint8_t wrong[32];
    fill_bytes(KEY, SHORT_KEY, 3);
    fill_bytes(MSG, MSG_LEN, 5);
    CHECK(t, hmac_sha256(KEY, SHORT_KEY, MSG, MSG_LEN, mac));
    memcpy(wrong, mac, 32);
    wrong[31] ^= 1;
    CHECK(t, !verify_leaves(mac, 32, mac));
    CHECK(t, !verify_leaves(wrong, 32, mac));
}

static bool decode_leaves(const uint8_t *decoded) {
    static uint8_t out[32];
    scrub();
    if (!hmac_hex_decode(JEFE_HEX, 64, out)) {
        return true;
    }
    memcpy(NEEDLE, decoded, RUN);
    return g_probe(NEEDLE, RUN);
}

static void t_hmac_hex_decode_leaves_no_decoded_byte(ctest_t *t) {
    static uint8_t decoded[32];
    static const uint8_t jefe[RUN] = {0x5b, 0xdc, 0xc1, 0x46, 0xbf, 0x60, 0x75, 0x4e, 0x6a, 0x04, 0x24, 0x26, 0x08, 0x95, 0x75, 0xc7};
    memcpy(decoded, jefe, RUN);
    CHECK(t, hmac_hex_decode(JEFE_HEX, 64, TAG));
    CHECK(t, memcmp(TAG, jefe, RUN) == 0);
    CHECK(t, !decode_leaves(decoded));
}

static void t_the_results_are_unchanged_by_the_scrub_and_the_probe(ctest_t *t) {
    static const char key[] = "Jefe";
    static const char msg[] = "what do ya want for nothing?";
    static uint8_t expected[32];
    CHECK(t, hmac_hex_decode(JEFE_HEX, 64, expected));
    scrub();
    CHECK(t, hmac_sha256((const uint8_t *)key, 4, (const uint8_t *)msg, strlen(msg), TAG));
    CHECK(t, memcmp(TAG, expected, 32) == 0);
    CHECK(t, hmac_sha256_verify((const uint8_t *)key, 4, (const uint8_t *)msg, strlen(msg), expected, 32));
}

CTEST_SUITE("hmac_wipe",
    {"the_probe_finds_bytes_a_function_leaves_behind", t_the_probe_finds_bytes_a_function_leaves_behind},
    {"hmac_sha256_leaves_no_key_block_pad_or_digest_of_a_short_key",
     t_hmac_sha256_leaves_no_key_block_pad_or_digest_of_a_short_key},
    {"hmac_sha256_leaves_no_key_block_pad_or_digest_of_a_long_key",
     t_hmac_sha256_leaves_no_key_block_pad_or_digest_of_a_long_key},
    {"hmac_sha256_verify_leaves_no_mac", t_hmac_sha256_verify_leaves_no_mac},
    {"hmac_hex_decode_leaves_no_decoded_byte", t_hmac_hex_decode_leaves_no_decoded_byte},
    {"the_results_are_unchanged_by_the_scrub_and_the_probe", t_the_results_are_unchanged_by_the_scrub_and_the_probe})
