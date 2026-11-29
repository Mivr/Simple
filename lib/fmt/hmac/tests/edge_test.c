/* Tests for hmac.h: hmac_sha256 key sizes around the block size, empty inputs, NULL rules and output hygiene.
 * Public header only. Expected values: Python's hmac/hashlib (an independent implementation). */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/hmac/hmac.h"

#define EMPTY_EMPTY "b613679a0814d9ec772f95d778c35fc5ff1697c493715653c6c712144292c5ad"
#define EMPTY_KEY_ABC "fd7adb152c05ef80dccf50a1fa4c05d5a3ec6da95575fc312ae7c5d091836351"
#define CASE1_EMPTY_MSG "999a901219f032cd497cadb5e6051e97b6a29ab297bd6ae722bd6062a2f59542"
#define K63_ABC "3e2fc5393c46a85ed224f5b7c14eb48d64a4f8189260a7114494668fc65e3269"
#define K64_ABC "15016b968c5522c98d29222219a892f1d8dbff429330fb9ac1c742a3e7f3024f"
#define K65_ABC "70515d03833af111b6854cbabff64871928ceee1aeaa444be5dfa4599e527233"
#define SHA256_K65 "9f7dc47107b750a1f3d35db5d9547f24ef40da5b731b9540d4f43710a154f6c9"

static uint8_t K[80];
static uint8_t OUT[40];
static const uint8_t ABC[] = {'a', 'b', 'c'};

static int hexval(char c) { return c <= '9' ? c - '0' : c - 'a' + 10; }

static void unhex(const char *h, uint8_t b[32]) {
    for (size_t i = 0; i < 32; i++) b[i] = (uint8_t)(hexval(h[2 * i]) * 16 + hexval(h[2 * i + 1]));
}

static int untouched(const uint8_t *p, size_t n, uint8_t fill) {
    for (size_t i = 0; i < n; i++)
        if (p[i] != fill) return 0;
    return 1;
}

/* K[i] = 7i + 1 (mod 256): no two neighbouring bytes are equal; K[0..72] are all nonzero. */
static void fill_key(void) {
    for (size_t i = 0; i < sizeof K; i++) K[i] = (uint8_t)(i * 7 + 1);
}

static void expect(ctest_t *t, const uint8_t *key, size_t kl, const uint8_t *msg, size_t ml, const char *hex) {
    uint8_t want[32];
    unhex(hex, want);
    memset(OUT, 0x5A, sizeof OUT);
    CHECK(t, hmac_sha256(key, kl, msg, ml, OUT));
    CHECK_EQ_MEM(t, OUT, 32, want, 32);
    CHECK(t, untouched(OUT + 32, sizeof OUT - 32, 0x5A));
}

static void t_empty_key_and_message(ctest_t *t) {
    expect(t, NULL, 0, NULL, 0, EMPTY_EMPTY);
    expect(t, K, 0, ABC, 0, EMPTY_EMPTY);
    expect(t, NULL, 0, ABC, 3, EMPTY_KEY_ABC);
    expect(t, K, 0, ABC, 3, EMPTY_KEY_ABC);
}

static void t_empty_message(ctest_t *t) {
    memset(K, 0x0b, 20);
    expect(t, K, 20, NULL, 0, CASE1_EMPTY_MSG);
    expect(t, K, 20, ABC, 0, CASE1_EMPTY_MSG);
}

static void t_key_63_64_65(ctest_t *t) {
    fill_key();
    expect(t, K, 63, ABC, 3, K63_ABC);
    expect(t, K, 64, ABC, 3, K64_ABC);
    expect(t, K, 65, ABC, 3, K65_ABC);
}

static void t_long_key_is_its_digest(ctest_t *t) {
    uint8_t d[32];
    fill_key();
    unhex(SHA256_K65, d);
    expect(t, d, 32, ABC, 3, K65_ABC);
    expect(t, K, 65, ABC, 3, K65_ABC);
}

static void t_zero_padding_of_short_key(ctest_t *t) {
    uint8_t z[64];
    memset(z, 0, sizeof z);
    for (size_t n = 0; n <= 64; n++) expect(t, z, n, ABC, 3, EMPTY_KEY_ABC);
}

static void t_only_kl_key_bytes_read(ctest_t *t) {
    fill_key();
    expect(t, K, 63, ABC, 3, K63_ABC); /* K[63] != 0 lies just past the key */
    uint8_t k64[64];
    memcpy(k64, K, 64);
    expect(t, k64, 64, ABC, 3, K64_ABC);
}

static void t_short_key_after_long_key(ctest_t *t) {
    /* the key block of an earlier call leaves nothing behind */
    fill_key();
    expect(t, K, 65, ABC, 3, K65_ABC);
    expect(t, NULL, 0, ABC, 3, EMPTY_KEY_ABC);
    expect(t, K, 64, ABC, 3, K64_ABC);
    expect(t, K, 0, ABC, 3, EMPTY_KEY_ABC);
    memset(K, 0x0b, 20);
    expect(t, K, 20, NULL, 0, CASE1_EMPTY_MSG);
}

static void t_null_with_length_rejected_writes_nothing(ctest_t *t) {
    fill_key();
    memset(OUT, 0xCC, sizeof OUT);
    CHECK(t, !hmac_sha256(NULL, 1, ABC, 3, OUT));
    CHECK(t, untouched(OUT, sizeof OUT, 0xCC));
    CHECK(t, !hmac_sha256(K, 4, NULL, 1, OUT));
    CHECK(t, untouched(OUT, sizeof OUT, 0xCC));
    CHECK(t, !hmac_sha256(NULL, 65, ABC, 3, OUT));
    CHECK(t, untouched(OUT, sizeof OUT, 0xCC));
    CHECK(t, !hmac_sha256(NULL, 2, NULL, 2, OUT));
    CHECK(t, untouched(OUT, sizeof OUT, 0xCC));
    CHECK(t, !hmac_sha256(NULL, 1, NULL, 0, OUT));
    CHECK(t, untouched(OUT, sizeof OUT, 0xCC));
    CHECK(t, !hmac_sha256(NULL, 0, NULL, 1, OUT));
    CHECK(t, untouched(OUT, sizeof OUT, 0xCC));
    CHECK(t, !hmac_sha256(K, 0, NULL, 1, OUT));
    CHECK(t, untouched(OUT, sizeof OUT, 0xCC));
}

static void t_null_out_rejected(ctest_t *t) {
    fill_key();
    CHECK(t, !hmac_sha256(K, 4, ABC, 3, NULL));
    CHECK(t, !hmac_sha256(NULL, 0, NULL, 0, NULL));
    CHECK(t, !hmac_sha256(K, 65, ABC, 3, NULL));
    expect(t, NULL, 0, ABC, 3, EMPTY_KEY_ABC);
}

static void t_output_independent_of_prefill(ctest_t *t) {
    uint8_t want[32];
    uint8_t a[40];
    uint8_t b[40];
    unhex(EMPTY_KEY_ABC, want);
    memset(a, 0x00, sizeof a);
    memset(b, 0xFF, sizeof b);
    CHECK(t, hmac_sha256(NULL, 0, ABC, 3, a));
    CHECK(t, hmac_sha256(NULL, 0, ABC, 3, b));
    CHECK_EQ_MEM(t, a, 32, want, 32);
    CHECK_EQ_MEM(t, b, 32, want, 32);
    CHECK(t, untouched(a + 32, 8, 0x00));
    CHECK(t, untouched(b + 32, 8, 0xFF));
}

static void t_key_and_message_order_matter(ctest_t *t) {
    uint8_t x[32];
    uint8_t y[32];
    CHECK(t, hmac_sha256((const uint8_t *)"key", 3, ABC, 3, x));
    CHECK(t, hmac_sha256(ABC, 3, (const uint8_t *)"key", 3, y));
    CHECK(t, memcmp(x, y, 32) != 0);
}

CTEST_SUITE("hmac_edge",
    {"empty_key_and_message", t_empty_key_and_message},
    {"empty_message", t_empty_message},
    {"key_63_64_65", t_key_63_64_65},
    {"long_key_is_its_digest", t_long_key_is_its_digest},
    {"zero_padding_of_short_key", t_zero_padding_of_short_key},
    {"only_kl_key_bytes_read", t_only_kl_key_bytes_read},
    {"short_key_after_long_key", t_short_key_after_long_key},
    {"null_with_length_rejected_writes_nothing", t_null_with_length_rejected_writes_nothing},
    {"null_out_rejected", t_null_out_rejected},
    {"output_independent_of_prefill", t_output_independent_of_prefill},
    {"key_and_message_order_matter", t_key_and_message_order_matter})
