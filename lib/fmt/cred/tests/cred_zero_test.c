#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/cred/tests/credfx.h"

enum { KEY_BYTES = 32, SMALL_ROOM = 48, PATTERN = 0x5A };

static const char icash_secret[] = "Inv3ntedIcashSecretValue";
static const char viva_secret[] = "Inv3ntedVivaClientSecret";
static const char manage_hex[] = "c0ffee00deadbeef0123456789abcdeffedcba98765432100011223344556677";
static const unsigned char manage_raw[KEY_BYTES] = {0xc0, 0xff, 0xee, 0x00, 0xde, 0xad, 0xbe, 0xef, 0x01, 0x23, 0x45,
                                                    0x67, 0x89, 0xab, 0xcd, 0xef, 0xfe, 0xdc, 0xba, 0x98, 0x76, 0x54,
                                                    0x32, 0x10, 0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77};

static const credfx_secret g_secrets[] = {{"ICASH_SECRET", icash_secret, "pos.example", false},
                                          {"VIVA_CLIENT_SECRET", viva_secret, "pos.example", false},
                                          {"D1_MANAGE_KEY", manage_hex, "pos.example", false},
                                          {"ses", "Inv3ntedSessionValue", "pos.example", true}};
static const credfx_store g_store = {g_secrets, 4, "pos.example"};

static credfx_template g_built;
static credfx_filled g_filled;
static char g_small[SMALL_ROOM];
static char g_long_text[CRED_BODY_MAX];

static bool raw_key_anywhere(const char *storage, size_t cap) {
    for (size_t index = 0; index + KEY_BYTES <= cap; index++) {
        if (memcmp(storage + index, manage_raw, KEY_BYTES) == 0) {
            return true;
        }
    }
    return false;
}

static bool secrets_nowhere(const char *storage, size_t cap) {
    bool texts = credfx_holds(storage, cap, icash_secret) || credfx_holds(storage, cap, viva_secret) ||
                 credfx_holds(storage, cap, manage_hex) || credfx_holds(storage, cap, "Inv3ntedSessionValue");
    return !texts && !raw_key_anywhere(storage, cap);
}

static bool clean_after_output(void) {
    size_t used = core_buf_len(&g_filled.buf);
    return credfx_zero_after(g_filled.storage, used, sizeof g_filled.storage) &&
           secrets_nowhere(g_filled.storage, sizeof g_filled.storage);
}

static bool clean_and_empty(void) {
    return core_buf_len(&g_filled.buf) == 0 && credfx_zero_after(g_filled.storage, 0, sizeof g_filled.storage);
}

static cred_rc fill_built(void) {
    return credfx_fill(&g_filled, credfx_str(&g_built), &g_store);
}

static void t_a_signature_leaves_no_secret_byte_beside_its_output(ctest_t *test) {
    credfx_clear(&g_built);
    credfx_op(&g_built, CRED_HEX_UPPER, 1, 0);
    credfx_op(&g_built, CRED_HMAC_SHA256, 2, 0);
    credfx_text(&g_built, CRED_SECRET, "ICASH_SECRET");
    credfx_op(&g_built, CRED_GROUP, 2, 0);
    credfx_text(&g_built, CRED_LITERAL, "1764000123");
    credfx_text(&g_built, CRED_TAKEN, "ses");
    CHECK(test, fill_built() == CRED_OK);
    CHECK_EQ_U64(test, core_buf_len(&g_filled.buf), 64);
    CHECK(test, clean_after_output());
}

static void t_a_basic_value_leaves_no_raw_secret(ctest_t *test) {
    credfx_clear(&g_built);
    credfx_op(&g_built, CRED_BASE64, 1, 0);
    credfx_op(&g_built, CRED_GROUP, 3, 0);
    credfx_text(&g_built, CRED_LITERAL, "client");
    credfx_text(&g_built, CRED_LITERAL, ":");
    credfx_text(&g_built, CRED_SECRET, "VIVA_CLIENT_SECRET");
    CHECK(test, fill_built() == CRED_OK);
    CHECK(test, clean_after_output());
}

static void write_manage_token(void) {
    credfx_clear(&g_built);
    credfx_op(&g_built, CRED_JSON_STRING, 1, 0);
    credfx_op(&g_built, CRED_BASE64URL, 1, 0);
    credfx_op(&g_built, CRED_TRUNCATE, 1, 18);
    credfx_op(&g_built, CRED_HMAC_SHA256, 2, 0);
    credfx_op(&g_built, CRED_HEX_DECODE, 1, 0);
    credfx_text(&g_built, CRED_SECRET, "D1_MANAGE_KEY");
    credfx_text(&g_built, CRED_LITERAL, "3f2a6c1e-8d4b-4e7a-9c5d-1a2b3c4d5e6f");
}

static void t_a_derived_token_leaves_neither_the_key_text_nor_its_bytes(ctest_t *test) {
    write_manage_token();
    CHECK(test, fill_built() == CRED_OK);
    CHECK_EQ_U64(test, core_buf_len(&g_filled.buf), 26);
    CHECK(test, clean_after_output());
}

static void t_a_missing_secret_after_a_copied_one_leaves_everything_zero(ctest_t *test) {
    credfx_clear(&g_built);
    credfx_op(&g_built, CRED_GROUP, 3, 0);
    credfx_text(&g_built, CRED_SECRET, "ICASH_SECRET");
    credfx_text(&g_built, CRED_SECRET, "VIVA_CLIENT_SECRET");
    credfx_text(&g_built, CRED_SECRET, "NOT_CONFIGURED");
    CHECK(test, fill_built() == CRED_NO_SECRET);
    CHECK(test, clean_and_empty());
}

static void t_a_too_long_result_after_a_copied_secret_leaves_everything_zero(ctest_t *test) {
    memset(g_long_text, 'x', sizeof g_long_text);
    g_long_text[12300] = '\0';
    credfx_clear(&g_built);
    credfx_op(&g_built, CRED_BASE64, 1, 0);
    credfx_op(&g_built, CRED_GROUP, 2, 0);
    credfx_text(&g_built, CRED_SECRET, "VIVA_CLIENT_SECRET");
    credfx_text(&g_built, CRED_LITERAL, g_long_text);
    CHECK(test, fill_built() == CRED_TOO_LONG);
    CHECK(test, clean_and_empty());
}

static void t_a_bad_hex_key_after_copy_leaves_everything_zero(ctest_t *test) {
    credfx_clear(&g_built);
    credfx_op(&g_built, CRED_HEX_DECODE, 1, 0);
    credfx_op(&g_built, CRED_GROUP, 2, 0);
    credfx_text(&g_built, CRED_SECRET, "D1_MANAGE_KEY");
    credfx_text(&g_built, CRED_LITERAL, "zz");
    CHECK(test, fill_built() == CRED_MALFORMED);
    CHECK(test, clean_and_empty());
}

static void t_a_small_output_buffer_is_zeroed_after_a_failed_fill(ctest_t *test) {
    core_buf_t buf;
    cred_filled filled;
    cred_source source = credfx_source(&g_store);
    write_manage_token();
    memset(g_small, PATTERN, sizeof g_small);
    (void)core_buf_init(&buf, g_small, sizeof g_small);
    memset(&filled, 0, sizeof filled);
    filled.out = &buf;
    filled.most = CRED_BODY_MAX;
    CHECK(test, cred_fill(credfx_str(&g_built), &source, &filled) == CRED_TOO_LONG);
    CHECK_EQ_U64(test, core_buf_len(&buf), 0);
    CHECK(test, credfx_zero_after(g_small, 0, sizeof g_small));
    CHECK_EQ_U64(test, filled.spans, 0);
}

static void t_earlier_content_survives_and_nothing_follows_the_output(ctest_t *test) {
    cred_source source = credfx_source(&g_store);
    credfx_prepare(&g_filled, sizeof g_filled.storage, CRED_BODY_MAX);
    core_buf_put_str(&g_filled.buf, credfx_view("/path?x=1"));
    write_manage_token();
    CHECK(test, cred_fill(credfx_str(&g_built), &source, &g_filled.filled) == CRED_OK);
    CHECK_EQ_U64(test, core_buf_len(&g_filled.buf), 9 + 26);
    CHECK(test, clean_after_output());
    CHECK(test, cred_fill(credfx_str(&g_built), NULL, &g_filled.filled) == CRED_MALFORMED);
    CHECK_EQ_U64(test, core_buf_len(&g_filled.buf), 9 + 26);
    CHECK(test, clean_after_output());
}

static void t_every_failure_of_every_form_leaves_the_storage_zero(ctest_t *test) {
    static const char *const missing[] = {"ICASH_SECRET", "VIVA_CLIENT_SECRET", "D1_MANAGE_KEY"};
    for (size_t index = 0; index < sizeof missing / sizeof missing[0]; index++) {
        credfx_store partial = {g_secrets, 4, "other.example"};
        write_manage_token();
        CHECK(test, credfx_fill(&g_filled, credfx_str(&g_built), &partial) == CRED_NO_SECRET);
        CHECK(test, clean_and_empty());
        credfx_clear(&g_built);
        credfx_op(&g_built, CRED_GROUP, 2, 0);
        credfx_text(&g_built, CRED_SECRET, missing[index]);
        credfx_text(&g_built, CRED_TAKEN, "ses");
        partial.host = "pos.example";
        partial.count = 3;
        CHECK(test, credfx_fill(&g_filled, credfx_str(&g_built), &partial) == CRED_NO_SECRET);
        CHECK(test, clean_and_empty());
    }
}

CTEST_SUITE("cred_zero",
            {"a_signature_leaves_no_secret_byte_beside_its_output",
             t_a_signature_leaves_no_secret_byte_beside_its_output},
            {"a_basic_value_leaves_no_raw_secret", t_a_basic_value_leaves_no_raw_secret},
            {"a_derived_token_leaves_neither_the_key_text_nor_its_bytes",
             t_a_derived_token_leaves_neither_the_key_text_nor_its_bytes},
            {"a_missing_secret_after_a_copied_one_leaves_everything_zero",
             t_a_missing_secret_after_a_copied_one_leaves_everything_zero},
            {"a_too_long_result_after_a_copied_secret_leaves_everything_zero",
             t_a_too_long_result_after_a_copied_secret_leaves_everything_zero},
            {"a_bad_hex_key_after_copy_leaves_everything_zero", t_a_bad_hex_key_after_copy_leaves_everything_zero},
            {"a_small_output_buffer_is_zeroed_after_a_failed_fill", t_a_small_output_buffer_is_zeroed_after_a_failed_fill},
            {"earlier_content_survives_and_nothing_follows_the_output",
             t_earlier_content_survives_and_nothing_follows_the_output},
            {"every_failure_of_every_form_leaves_the_storage_zero", t_every_failure_of_every_form_leaves_the_storage_zero})
