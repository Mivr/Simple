#include "ctest/ctest.h"
#include "systems/club/access/tokencheck/tests/tkfx.h"

static void check_is(ctest_t *t, tkfx_token_t id, tokencheck_verdict_t expected) {
    CHECK_EQ_STR(t, tokencheck_word(tkfx_check_id(id)), tokencheck_word(expected));
}

static void t_an_issuer_missing_twice_or_not_a_string_is_issuer(ctest_t *t) {
    check_is(t, TKFX_ISS_MISSING, TOKENCHECK_E_ISSUER);
    check_is(t, TKFX_ISS_TWICE, TOKENCHECK_E_ISSUER);
    check_is(t, TKFX_ISS_NUMBER, TOKENCHECK_E_ISSUER);
}

static void t_an_issuer_that_differs_by_one_byte_is_issuer(ctest_t *t) {
    check_is(t, TKFX_ISS_SLASH, TOKENCHECK_E_ISSUER);
    check_is(t, TKFX_ISS_UPPER, TOKENCHECK_E_ISSUER);
    check_is(t, TKFX_ISS_SUFFIX, TOKENCHECK_E_ISSUER);
}

static void t_an_issuer_longer_than_the_limit_is_issuer(ctest_t *t) {
    tokencheck_config_t config = *tkfx_config();
    check_is(t, TKFX_ISS_LONG, TOKENCHECK_E_ISSUER);
    CHECK(t, TOKENCHECK_ISSUER_MAX == 8 + KEYWIRE_HOST_MAX);
    config.issuer.len = 0;
    CHECK(t, !tokencheck_config_ok(&config));
}

static void t_an_audience_missing_twice_or_of_the_wrong_type_is_audience(ctest_t *t) {
    check_is(t, TKFX_AUD_MISSING, TOKENCHECK_E_AUDIENCE);
    check_is(t, TKFX_AUD_TWICE, TOKENCHECK_E_AUDIENCE);
    check_is(t, TKFX_AUD_NUMBER, TOKENCHECK_E_AUDIENCE);
    check_is(t, TKFX_AUD_OBJECT, TOKENCHECK_E_AUDIENCE);
    check_is(t, TKFX_AUD_NESTED, TOKENCHECK_E_AUDIENCE);
    check_is(t, TKFX_AUD_ARRAY_NUMBER, TOKENCHECK_E_AUDIENCE);
}

static void t_an_audience_without_the_tag_is_audience(ctest_t *t) {
    check_is(t, TKFX_AUD_OTHER, TOKENCHECK_E_AUDIENCE);
    check_is(t, TKFX_AUD_PREFIX, TOKENCHECK_E_AUDIENCE);
    check_is(t, TKFX_AUD_ARRAY_WITHOUT, TOKENCHECK_E_AUDIENCE);
    check_is(t, TKFX_AUD_EMPTY_ARRAY, TOKENCHECK_E_AUDIENCE);
}

static void t_exp_missing_twice_or_not_an_integer_is_times(ctest_t *t) {
    check_is(t, TKFX_EXP_MISSING, TOKENCHECK_E_TIMES);
    check_is(t, TKFX_EXP_TWICE, TOKENCHECK_E_TIMES);
    check_is(t, TKFX_EXP_STRING, TOKENCHECK_E_TIMES);
    check_is(t, TKFX_EXP_FLOAT, TOKENCHECK_E_TIMES);
    check_is(t, TKFX_EXP_DECIMAL, TOKENCHECK_E_TIMES);
    check_is(t, TKFX_EXP_TOO_BIG, TOKENCHECK_E_TIMES);
}

static void t_nbf_twice_or_not_an_integer_is_times(ctest_t *t) {
    check_is(t, TKFX_NBF_TWICE, TOKENCHECK_E_TIMES);
    check_is(t, TKFX_NBF_STRING, TOKENCHECK_E_TIMES);
    check_is(t, TKFX_NBF_NULL, TOKENCHECK_E_TIMES);
}

static void t_an_email_missing_twice_or_not_a_string_is_email(ctest_t *t) {
    check_is(t, TKFX_EMAIL_MISSING, TOKENCHECK_E_EMAIL);
    check_is(t, TKFX_EMAIL_TWICE, TOKENCHECK_E_EMAIL);
    check_is(t, TKFX_EMAIL_NUMBER, TOKENCHECK_E_EMAIL);
    check_is(t, TKFX_EMAIL_ARRAY, TOKENCHECK_E_EMAIL);
}

static void t_an_email_of_255_bytes_or_empty_is_email(ctest_t *t) {
    check_is(t, TKFX_EMAIL_255, TOKENCHECK_E_EMAIL);
    check_is(t, TKFX_EMAIL_EMPTY, TOKENCHECK_E_EMAIL);
}

static void t_an_email_with_a_control_byte_a_space_or_no_at_is_email(ctest_t *t) {
    check_is(t, TKFX_EMAIL_SPACE, TOKENCHECK_E_EMAIL);
    check_is(t, TKFX_EMAIL_NO_AT, TOKENCHECK_E_EMAIL);
    check_is(t, TKFX_EMAIL_NUL, TOKENCHECK_E_EMAIL);
    check_is(t, TKFX_EMAIL_DEL, TOKENCHECK_E_EMAIL);
    check_is(t, TKFX_EMAIL_TAB, TOKENCHECK_E_EMAIL);
}

static void t_a_refused_email_is_never_copied_out(ctest_t *t) {
    const tokencheck_result_t *out = tkfx_result();
    check_is(t, TKFX_EMAIL_SPACE, TOKENCHECK_E_EMAIL);
    CHECK_EQ_U64(t, out->email_len, 0);
    CHECK_EQ_I64(t, out->email[0], 0);
    check_is(t, TKFX_EMAIL_255, TOKENCHECK_E_EMAIL);
    CHECK_EQ_U64(t, out->email_len, 0);
    CHECK_EQ_I64(t, out->email[0], 0);
}

CTEST_SUITE("tokencheck_claims",
            {"an_issuer_missing_twice_or_not_a_string_is_issuer", t_an_issuer_missing_twice_or_not_a_string_is_issuer},
            {"an_issuer_that_differs_by_one_byte_is_issuer", t_an_issuer_that_differs_by_one_byte_is_issuer},
            {"an_issuer_longer_than_the_limit_is_issuer", t_an_issuer_longer_than_the_limit_is_issuer},
            {"an_audience_missing_twice_or_of_the_wrong_type_is_audience",
             t_an_audience_missing_twice_or_of_the_wrong_type_is_audience},
            {"an_audience_without_the_tag_is_audience", t_an_audience_without_the_tag_is_audience},
            {"exp_missing_twice_or_not_an_integer_is_times", t_exp_missing_twice_or_not_an_integer_is_times},
            {"nbf_twice_or_not_an_integer_is_times", t_nbf_twice_or_not_an_integer_is_times},
            {"an_email_missing_twice_or_not_a_string_is_email", t_an_email_missing_twice_or_not_a_string_is_email},
            {"an_email_of_255_bytes_or_empty_is_email", t_an_email_of_255_bytes_or_empty_is_email},
            {"an_email_with_a_control_byte_a_space_or_no_at_is_email",
             t_an_email_with_a_control_byte_a_space_or_no_at_is_email},
            {"a_refused_email_is_never_copied_out", t_a_refused_email_is_never_copied_out})
