/* Tests for hmac.h: hmac_sha256_verify accepts only the exact 32-byte tag. Every single-bit flip, every wrong length
 * and every NULL rule is refused. Public header only. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/hmac/hmac.h"

/* RFC 4231 case 2 */
#define JEFE_HEX "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843"
#define JEFE_MSG "what do ya want for nothing?"
/* RFC 4231 case 6 */
#define C6_HEX "60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54"
#define C6_MSG "Test Using Larger Than Block-Size Key - Hash Key First"

static uint8_t TAG[48];
static uint8_t KEY[131];

static int hexval(char c) { return c <= '9' ? c - '0' : c - 'a' + 10; }

static void unhex(const char *h, uint8_t b[32]) {
    for (size_t i = 0; i < 32; i++) b[i] = (uint8_t)(hexval(h[2 * i]) * 16 + hexval(h[2 * i + 1]));
}

static bool jefe(const uint8_t *tag, size_t tl) {
    return hmac_sha256_verify((const uint8_t *)"Jefe", 4, (const uint8_t *)JEFE_MSG, strlen(JEFE_MSG), tag, tl);
}

static void t_exact_tag_accepted(ctest_t *t) {
    unhex(JEFE_HEX, TAG);
    CHECK(t, jefe(TAG, 32));
    memset(KEY, 0xaa, sizeof KEY);
    unhex(C6_HEX, TAG);
    CHECK(t, hmac_sha256_verify(KEY, 131, (const uint8_t *)C6_MSG, strlen(C6_MSG), TAG, 32));
}

static void t_every_single_bit_flip_refused(ctest_t *t) {
    uint8_t good[32];
    unhex(JEFE_HEX, good);
    for (size_t bit = 0; bit < 256; bit++) {
        memcpy(TAG, good, 32);
        TAG[bit / 8] = (uint8_t)(TAG[bit / 8] ^ (1u << (bit % 8)));
        CHECK(t, !jefe(TAG, 32));
    }
    memcpy(TAG, good, 32);
    CHECK(t, jefe(TAG, 32));
}

static void t_every_single_bit_flip_refused_long_key(ctest_t *t) {
    uint8_t good[32];
    unhex(C6_HEX, good);
    memset(KEY, 0xaa, sizeof KEY);
    for (size_t bit = 0; bit < 256; bit++) {
        memcpy(TAG, good, 32);
        TAG[bit / 8] = (uint8_t)(TAG[bit / 8] ^ (1u << (bit % 8)));
        CHECK(t, !hmac_sha256_verify(KEY, 131, (const uint8_t *)C6_MSG, strlen(C6_MSG), TAG, 32));
    }
}

static void t_wrong_length_refused(ctest_t *t) {
    unhex(JEFE_HEX, TAG);
    memset(TAG + 32, 0, sizeof TAG - 32);
    for (size_t tl = 0; tl <= sizeof TAG; tl++) {
        if (tl != 32) CHECK(t, !jefe(TAG, tl));
    }
    CHECK(t, !jefe(TAG, SIZE_MAX));
    CHECK(t, jefe(TAG, 32));
}

static void t_bytes_past_the_tag_ignored(ctest_t *t) {
    unhex(JEFE_HEX, TAG);
    memset(TAG + 32, 0x00, sizeof TAG - 32);
    CHECK(t, jefe(TAG, 32));
    memset(TAG + 32, 0xFF, sizeof TAG - 32);
    CHECK(t, jefe(TAG, 32));
    memset(TAG + 32, 0x5c, sizeof TAG - 32);
    CHECK(t, jefe(TAG, 32));
}

static void t_wrong_key_or_message_refused(ctest_t *t) {
    unhex(JEFE_HEX, TAG);
    const uint8_t *m = (const uint8_t *)JEFE_MSG;
    size_t ml = strlen(JEFE_MSG);
    CHECK(t, !hmac_sha256_verify((const uint8_t *)"Jeff", 4, m, ml, TAG, 32));
    CHECK(t, !hmac_sha256_verify((const uint8_t *)"Jefe", 3, m, ml, TAG, 32));
    CHECK(t, !hmac_sha256_verify((const uint8_t *)"Jefe", 4, m, ml - 1, TAG, 32));
    CHECK(t, !hmac_sha256_verify(NULL, 0, m, ml, TAG, 32));
    CHECK(t, !hmac_sha256_verify((const uint8_t *)"Jefe", 4, NULL, 0, TAG, 32));
}

static void t_zero_tag_refused(ctest_t *t) {
    memset(TAG, 0, sizeof TAG);
    CHECK(t, !jefe(TAG, 32));
    CHECK(t, !hmac_sha256_verify(NULL, 0, NULL, 0, TAG, 32));
    memset(TAG, 0xFF, sizeof TAG);
    CHECK(t, !jefe(TAG, 32));
}

static void t_empty_inputs_accepted(ctest_t *t) {
    unhex("b613679a0814d9ec772f95d778c35fc5ff1697c493715653c6c712144292c5ad", TAG);
    CHECK(t, hmac_sha256_verify(NULL, 0, NULL, 0, TAG, 32));
    CHECK(t, hmac_sha256_verify(KEY, 0, KEY, 0, TAG, 32));
}

static void t_null_rules(ctest_t *t) {
    unhex(JEFE_HEX, TAG);
    const uint8_t *m = (const uint8_t *)JEFE_MSG;
    size_t ml = strlen(JEFE_MSG);
    CHECK(t, !hmac_sha256_verify((const uint8_t *)"Jefe", 4, m, ml, NULL, 32));
    CHECK(t, !hmac_sha256_verify((const uint8_t *)"Jefe", 4, m, ml, NULL, 0));
    CHECK(t, !hmac_sha256_verify(NULL, 4, m, ml, TAG, 32));
    CHECK(t, !hmac_sha256_verify((const uint8_t *)"Jefe", 4, NULL, ml, TAG, 32));
    /* the empty key's tag with a NULL key and kl > 0 is still refused */
    unhex("b613679a0814d9ec772f95d778c35fc5ff1697c493715653c6c712144292c5ad", TAG);
    CHECK(t, !hmac_sha256_verify(NULL, 1, NULL, 0, TAG, 32));
    CHECK(t, !hmac_sha256_verify(NULL, 0, NULL, 1, TAG, 32));
    CHECK(t, hmac_sha256_verify(NULL, 0, NULL, 0, TAG, 32));
}

static void t_tag_unchanged(ctest_t *t) {
    uint8_t copy[48];
    unhex(JEFE_HEX, TAG);
    TAG[0] = (uint8_t)(TAG[0] ^ 1u);
    memcpy(copy, TAG, sizeof copy);
    CHECK(t, !jefe(TAG, 32));
    CHECK_EQ_MEM(t, TAG, sizeof TAG, copy, sizeof copy);
}

CTEST_SUITE("hmac_verify",
    {"exact_tag_accepted", t_exact_tag_accepted},
    {"every_single_bit_flip_refused", t_every_single_bit_flip_refused},
    {"every_single_bit_flip_refused_long_key", t_every_single_bit_flip_refused_long_key},
    {"wrong_length_refused", t_wrong_length_refused},
    {"bytes_past_the_tag_ignored", t_bytes_past_the_tag_ignored},
    {"wrong_key_or_message_refused", t_wrong_key_or_message_refused},
    {"zero_tag_refused", t_zero_tag_refused},
    {"empty_inputs_accepted", t_empty_inputs_accepted},
    {"null_rules", t_null_rules},
    {"tag_unchanged", t_tag_unchanged})
