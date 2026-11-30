#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/access/tokencheck/tests/tkfx.h"

static bool zero_after(const char *bytes, size_t from, size_t size) {
    for (size_t at = from; at < size; at++) {
        if (bytes[at] != 0) {
            return false;
        }
    }
    return true;
}

static void check_passes_as_ana(ctest_t *t, tkfx_token_t id) {
    const tokencheck_result_t *out = tkfx_result();
    CHECK_EQ_I64(t, tkfx_check_id(id), TOKENCHECK_OK);
    CHECK_EQ_STR(t, out->email, tkfx_email);
    CHECK_EQ_U64(t, out->email_len, strlen(tkfx_email));
    CHECK_EQ_U64(t, out->identity, TOKENCHECK_IDENTITY_EMAIL);
    CHECK(t, zero_after(out->client_id, 0, sizeof out->client_id));
    CHECK(t, zero_after(out->email, out->email_len, sizeof out->email));
    CHECK(t, zero_after(out->kid, out->kid_len, sizeof out->kid));
}

static void t_a_2048_bit_token_with_aud_as_an_array_passes(ctest_t *t) {
    const tokencheck_result_t *out = tkfx_result();
    check_passes_as_ana(t, TKFX_OK_2048);
    CHECK_EQ_STR(t, out->kid, tkfx_kid_2048);
    CHECK_EQ_U64(t, out->kid_len, strlen(tkfx_kid_2048));
    CHECK_EQ_I64(t, out->exp_utc, TKFX_EXP);
    CHECK_EQ_I64(t, out->nbf_utc, TKFX_NBF);
    CHECK_EQ_U64(t, out->times, TOKENCHECK_HAS_EXP | TOKENCHECK_HAS_NBF);
}

static void t_a_4096_bit_token_with_aud_as_a_string_passes(ctest_t *t) {
    check_passes_as_ana(t, TKFX_OK_4096);
    CHECK_EQ_STR(t, tkfx_result()->kid, tkfx_kid_4096);
}

static void t_aud_matches_as_a_string_or_as_the_first_or_last_element(ctest_t *t) {
    check_passes_as_ana(t, TKFX_OK_AUD_STRING);
    check_passes_as_ana(t, TKFX_OK_AUD_FIRST);
    check_passes_as_ana(t, TKFX_OK_AUD_LAST);
}

static void t_a_token_without_nbf_passes_with_only_exp_read(ctest_t *t) {
    check_passes_as_ana(t, TKFX_OK_NO_NBF);
    CHECK_EQ_U64(t, tkfx_result()->times, TOKENCHECK_HAS_EXP);
    CHECK_EQ_I64(t, tkfx_result()->nbf_utc, 0);
}

static void t_a_kid_of_128_bytes_is_found_and_reported_whole(ctest_t *t) {
    check_passes_as_ana(t, TKFX_OK_KID_LONG);
    CHECK_EQ_STR(t, tkfx_result()->kid, tkfx_kid_long);
    CHECK_EQ_U64(t, tkfx_result()->kid_len, KEYWIRE_KID_BYTES);
}

static void t_an_email_of_254_bytes_is_the_longest_kept(ctest_t *t) {
    const tokencheck_result_t *out = tkfx_result();
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_OK_EMAIL_254), TOKENCHECK_OK);
    CHECK_EQ_U64(t, out->email_len, TOKENCHECK_EMAIL_BYTES - 1);
    CHECK_EQ_I64(t, out->email[TOKENCHECK_EMAIL_BYTES - 1], 0);
    CHECK_EQ_MEM(t, out->email + out->email_len - 12, 12, "@example.org", 12);
}

static void t_an_email_with_utf8_bytes_is_kept_as_utf8(ctest_t *t) {
    static const char expected[] = "an\xc3\xa1+\xc3\xa9@example.org";
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_OK_EMAIL_UTF8), TOKENCHECK_OK);
    CHECK_EQ_STR(t, tkfx_result()->email, expected);
}

static void t_times_at_the_ends_of_int64_never_overflow(ctest_t *t) {
    keywire_store_t *keys = tkfx_keys();
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_OK_FAR_TIMES), TOKENCHECK_OK);
    CHECK_EQ_I64(t, tkfx_result()->exp_utc, INT64_MAX);
    CHECK_EQ_I64(t, tkfx_result()->nbf_utc, INT64_MIN);
    keys->fetched_utc = INT64_MAX - 1;
    CHECK_EQ_I64(t, tkfx_check_at(TKFX_OK_FAR_TIMES, INT64_MAX), TOKENCHECK_OK);
    CHECK_EQ_I64(t, tkfx_check_at(TKFX_OK_2048, INT64_MAX), TOKENCHECK_E_EXPIRED);
    keys->fetched_utc = 1;
    CHECK_EQ_I64(t, tkfx_check_at(TKFX_OK_FAR_TIMES, 1), TOKENCHECK_OK);
    CHECK_EQ_I64(t, tkfx_check_at(TKFX_OK_2048, 1), TOKENCHECK_E_NOT_YET);
}

static void t_an_escaped_alg_that_unescapes_to_rs256_is_rs256(ctest_t *t) { check_passes_as_ana(t, TKFX_OK_ALG_ESCAPED); }

static void t_a_jku_header_is_ignored_and_the_store_decides(ctest_t *t) { check_passes_as_ana(t, TKFX_OK_JKU_IGNORED); }

static void t_a_token_of_exactly_8192_bytes_passes(ctest_t *t) {
    CHECK_EQ_U64(t, tkfx_token(TKFX_OK_8192).len, CLAIMS_TOKEN_MAX);
    check_passes_as_ana(t, TKFX_OK_8192);
}

static void t_the_result_holds_nothing_but_kid_times_and_email(ctest_t *t) {
    const tokencheck_result_t *out = tkfx_result();
    static tokencheck_result_t expected;
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_OK_2048), TOKENCHECK_OK);
    memset(&expected, 0, sizeof expected);
    expected.exp_utc = TKFX_EXP;
    expected.nbf_utc = TKFX_NBF;
    expected.times = TOKENCHECK_HAS_EXP | TOKENCHECK_HAS_NBF;
    expected.email_len = (uint16_t)strlen(tkfx_email);
    expected.kid_len = (uint8_t)strlen(tkfx_kid_2048);
    memcpy(expected.email, tkfx_email, expected.email_len);
    memcpy(expected.kid, tkfx_kid_2048, expected.kid_len);
    expected.identity = TOKENCHECK_IDENTITY_EMAIL;
    CHECK_EQ_MEM(t, out, sizeof *out, &expected, sizeof expected);
}

static void t_every_key_in_the_store_can_sign(ctest_t *t) {
    keywire_store_t *keys = tkfx_keys();
    keys->key[0] = keys->key[KEYWIRE_KEYS_CAP - 1];
    CHECK(t, tkfx_put_key(KEYWIRE_KEYS_CAP - 1, tkfx_kid_2048, tkfx_n_k2048, sizeof tkfx_n_k2048));
    keys->n_keys = KEYWIRE_KEYS_CAP;
    check_passes_as_ana(t, TKFX_OK_2048);
    check_passes_as_ana(t, TKFX_OK_4096);
}

CTEST_SUITE("tokencheck_ok", {"a_2048_bit_token_with_aud_as_an_array_passes", t_a_2048_bit_token_with_aud_as_an_array_passes},
            {"a_4096_bit_token_with_aud_as_a_string_passes", t_a_4096_bit_token_with_aud_as_a_string_passes},
            {"aud_matches_as_a_string_or_as_the_first_or_last_element",
             t_aud_matches_as_a_string_or_as_the_first_or_last_element},
            {"a_token_without_nbf_passes_with_only_exp_read", t_a_token_without_nbf_passes_with_only_exp_read},
            {"a_kid_of_128_bytes_is_found_and_reported_whole", t_a_kid_of_128_bytes_is_found_and_reported_whole},
            {"an_email_of_254_bytes_is_the_longest_kept", t_an_email_of_254_bytes_is_the_longest_kept},
            {"an_email_with_utf8_bytes_is_kept_as_utf8", t_an_email_with_utf8_bytes_is_kept_as_utf8},
            {"times_at_the_ends_of_int64_never_overflow", t_times_at_the_ends_of_int64_never_overflow},
            {"an_escaped_alg_that_unescapes_to_rs256_is_rs256", t_an_escaped_alg_that_unescapes_to_rs256_is_rs256},
            {"a_jku_header_is_ignored_and_the_store_decides", t_a_jku_header_is_ignored_and_the_store_decides},
            {"a_token_of_exactly_8192_bytes_passes", t_a_token_of_exactly_8192_bytes_passes},
            {"the_result_holds_nothing_but_kid_times_and_email", t_the_result_holds_nothing_but_kid_times_and_email},
            {"every_key_in_the_store_can_sign", t_every_key_in_the_store_can_sign})
