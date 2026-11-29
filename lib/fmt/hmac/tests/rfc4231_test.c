/* Tests for hmac.h: every HMAC-SHA256 test case of RFC 4231 (section 4.2 to 4.8). Public header only. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/hmac/hmac.h"

static uint8_t KEY[131];
static uint8_t MSG[160];
static uint8_t OUT[40];

static int hexval(char c) { return c <= '9' ? c - '0' : c - 'a' + 10; }

/* Own decoder for the expected values (lowercase only), independent of hmac_hex_decode. */
static void unhex(const char *h, uint8_t *b, size_t n) {
    for (size_t i = 0; i < n; i++) b[i] = (uint8_t)(hexval(h[2 * i]) * 16 + hexval(h[2 * i + 1]));
}

/* Own comparison of the first n bytes (case 5 is truncated to 128 bits). */
static int same_prefix(const uint8_t *a, const uint8_t *b, size_t n) {
    for (size_t i = 0; i < n; i++)
        if (a[i] != b[i]) return 0;
    return 1;
}

static void expect(ctest_t *t, const uint8_t *key, size_t kl, const uint8_t *msg, size_t ml, const char *hex) {
    uint8_t want[32];
    unhex(hex, want, 32);
    memset(OUT, 0xA5, sizeof OUT);
    CHECK(t, hmac_sha256(key, kl, msg, ml, OUT));
    CHECK_EQ_MEM(t, OUT, 32, want, 32);
    for (size_t i = 32; i < sizeof OUT; i++) CHECK(t, OUT[i] == 0xA5);
}

static void t_case1(ctest_t *t) {
    memset(KEY, 0x0b, 20);
    expect(t, KEY, 20, (const uint8_t *)"Hi There", 8,
           "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7");
}

static void t_case2(ctest_t *t) {
    const char *m = "what do ya want for nothing?";
    expect(t, (const uint8_t *)"Jefe", 4, (const uint8_t *)m, strlen(m),
           "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843");
}

static void t_case3(ctest_t *t) {
    memset(KEY, 0xaa, 20);
    memset(MSG, 0xdd, 50);
    expect(t, KEY, 20, MSG, 50, "773ea91e36800e46854db8ebd09181a72959098b3ef8c122d9635514ced565fe");
}

static void t_case4(ctest_t *t) {
    for (size_t i = 0; i < 25; i++) KEY[i] = (uint8_t)(i + 1);
    memset(MSG, 0xcd, 50);
    expect(t, KEY, 25, MSG, 50, "82558a389a443c0ea4cc819899f2083a85f0faa3e578f8077a2e3ff46729665b");
}

static void t_case5_truncated_128(ctest_t *t) {
    const char *m = "Test With Truncation";
    uint8_t want[16];
    unhex("a3b6167473100ee06e0c796c2955552b", want, 16);
    memset(KEY, 0x0c, 20);
    memset(OUT, 0, sizeof OUT);
    CHECK(t, hmac_sha256(KEY, 20, (const uint8_t *)m, strlen(m), OUT));
    CHECK(t, same_prefix(OUT, want, 16));
    /* a 16-byte tag is not a tag: verify takes the full 32 bytes only */
    CHECK(t, !hmac_sha256_verify(KEY, 20, (const uint8_t *)m, strlen(m), want, 16));
}

static void t_case6_key_larger_than_block(ctest_t *t) {
    const char *m = "Test Using Larger Than Block-Size Key - Hash Key First";
    memset(KEY, 0xaa, 131);
    expect(t, KEY, 131, (const uint8_t *)m, strlen(m),
           "60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54");
}

static void t_case7_key_and_data_larger_than_block(ctest_t *t) {
    const char *m = "This is a test using a larger than block-size key and a larger than block-size data. "
                    "The key needs to be hashed before being used by the HMAC algorithm.";
    memset(KEY, 0xaa, 131);
    CHECK_EQ_U64(t, strlen(m), 152);
    expect(t, KEY, 131, (const uint8_t *)m, strlen(m),
           "9b09ffa71b942fcb27635fbcd5b0e944bfdc63644f0713938a7f51535c3a35e2");
}

static void t_cases_verify_true(ctest_t *t) {
    uint8_t tag[32];
    memset(KEY, 0x0b, 20);
    unhex("b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7", tag, 32);
    CHECK(t, hmac_sha256_verify(KEY, 20, (const uint8_t *)"Hi There", 8, tag, 32));
    unhex("5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843", tag, 32);
    const char *m2 = "what do ya want for nothing?";
    CHECK(t, hmac_sha256_verify((const uint8_t *)"Jefe", 4, (const uint8_t *)m2, strlen(m2), tag, 32));
    memset(KEY, 0xaa, 131);
    const char *m6 = "Test Using Larger Than Block-Size Key - Hash Key First";
    unhex("60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54", tag, 32);
    CHECK(t, hmac_sha256_verify(KEY, 131, (const uint8_t *)m6, strlen(m6), tag, 32));
}

CTEST_SUITE("hmac_rfc4231",
    {"case1", t_case1},
    {"case2", t_case2},
    {"case3", t_case3},
    {"case4", t_case4},
    {"case5_truncated_128", t_case5_truncated_128},
    {"case6_key_larger_than_block", t_case6_key_larger_than_block},
    {"case7_key_and_data_larger_than_block", t_case7_key_and_data_larger_than_block},
    {"cases_verify_true", t_cases_verify_true})
