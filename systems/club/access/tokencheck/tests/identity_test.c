#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/access/tokencheck/tests/tkfx.h"

enum { CLIENT_ID_LONGEST = TOKENCHECK_CLIENT_ID_BYTES - 1 };

static bool all_zero(const char *bytes, size_t from, size_t size) {
    for (size_t at = from; at < size; at++) {
        if (bytes[at] != 0) {
            return false;
        }
    }
    return true;
}

static void check_is(ctest_t *t, tkfx_token_t id, tokencheck_verdict_t expected) {
    CHECK_EQ_STR(t, tokencheck_word(tkfx_check_id(id)), tokencheck_word(expected));
}

static void check_refused_without_identity(ctest_t *t, tkfx_token_t id, tokencheck_verdict_t expected) {
    const tokencheck_result_t *out = tkfx_result();
    check_is(t, id, expected);
    CHECK_EQ_U64(t, out->identity, TOKENCHECK_IDENTITY_NONE);
    CHECK_EQ_U64(t, out->client_id_len, 0);
    CHECK(t, all_zero(out->client_id, 0, sizeof out->client_id));
    CHECK_EQ_U64(t, out->email_len, 0);
    CHECK(t, all_zero(out->email, 0, sizeof out->email));
}

static void check_passes_as_service(ctest_t *t, tkfx_token_t id) {
    const tokencheck_result_t *out = tkfx_result();
    CHECK_EQ_I64(t, tkfx_check_id(id), TOKENCHECK_OK);
    CHECK_EQ_U64(t, out->identity, TOKENCHECK_IDENTITY_SERVICE);
    CHECK_EQ_U64(t, out->email_len, 0);
    CHECK(t, all_zero(out->email, 0, sizeof out->email));
    CHECK(t, all_zero(out->client_id, out->client_id_len, sizeof out->client_id));
}

static void t_a_service_token_without_email_passes_as_its_client_id(ctest_t *t) {
    const tokencheck_result_t *out = tkfx_result();
    check_passes_as_service(t, TKFX_OK_SERVICE);
    CHECK_EQ_STR(t, out->client_id, tkfx_client_id);
    CHECK_EQ_U64(t, out->client_id_len, strlen(tkfx_client_id));
    CHECK_EQ_STR(t, out->kid, tkfx_kid_2048);
    CHECK_EQ_U64(t, out->times, TOKENCHECK_HAS_EXP);
    CHECK_EQ_I64(t, out->exp_utc, TKFX_EXP);
}

static void t_a_service_token_with_aud_as_a_string_passes(ctest_t *t) {
    check_passes_as_service(t, TKFX_OK_SERVICE_AUD_STRING);
    CHECK_EQ_STR(t, tkfx_result()->client_id, tkfx_client_id);
}

static void t_a_client_id_of_128_bytes_is_the_longest_kept(ctest_t *t) {
    const tokencheck_result_t *out = tkfx_result();
    check_passes_as_service(t, TKFX_OK_SERVICE_128);
    CHECK_EQ_U64(t, out->client_id_len, CLIENT_ID_LONGEST);
    CHECK_EQ_I64(t, out->client_id[CLIENT_ID_LONGEST], 0);
    CHECK_EQ_I64(t, out->client_id[0], 'c');
    CHECK_EQ_I64(t, out->client_id[CLIENT_ID_LONGEST - 1], 'c');
}

static void t_an_email_token_reports_the_email_identity(ctest_t *t) {
    const tokencheck_result_t *out = tkfx_result();
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_OK_2048), TOKENCHECK_OK);
    CHECK_EQ_U64(t, out->identity, TOKENCHECK_IDENTITY_EMAIL);
    CHECK_EQ_STR(t, out->email, tkfx_email);
    CHECK_EQ_U64(t, out->client_id_len, 0);
    CHECK(t, all_zero(out->client_id, 0, sizeof out->client_id));
}

static void t_a_token_with_email_and_common_name_is_the_person(ctest_t *t) {
    const tokencheck_result_t *out = tkfx_result();
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_OK_BOTH), TOKENCHECK_OK);
    CHECK_EQ_U64(t, out->identity, TOKENCHECK_IDENTITY_EMAIL);
    CHECK_EQ_STR(t, out->email, tkfx_email);
    CHECK_EQ_U64(t, out->client_id_len, 0);
    CHECK(t, all_zero(out->client_id, 0, sizeof out->client_id));
}

static void t_a_bad_email_is_never_rescued_by_a_common_name(ctest_t *t) {
    check_refused_without_identity(t, TKFX_BOTH_EMAIL_SPACE, TOKENCHECK_E_EMAIL);
    check_refused_without_identity(t, TKFX_BOTH_EMAIL_NULL, TOKENCHECK_E_EMAIL);
}

static void t_a_token_with_neither_email_nor_common_name_is_email(ctest_t *t) {
    check_refused_without_identity(t, TKFX_EMAIL_MISSING, TOKENCHECK_E_EMAIL);
    CHECK_EQ_I64(t, tokencheck_class(TOKENCHECK_E_EMAIL), TOKENCHECK_NO_EMAIL);
}

static void t_a_common_name_twice_or_not_a_string_is_email(ctest_t *t) {
    check_refused_without_identity(t, TKFX_SERVICE_TWICE, TOKENCHECK_E_EMAIL);
    check_refused_without_identity(t, TKFX_SERVICE_NUMBER, TOKENCHECK_E_EMAIL);
    check_refused_without_identity(t, TKFX_SERVICE_NULL, TOKENCHECK_E_EMAIL);
    check_refused_without_identity(t, TKFX_SERVICE_ARRAY, TOKENCHECK_E_EMAIL);
}

static void t_a_common_name_empty_or_of_129_bytes_is_email(ctest_t *t) {
    check_refused_without_identity(t, TKFX_SERVICE_EMPTY, TOKENCHECK_E_EMAIL);
    check_refused_without_identity(t, TKFX_SERVICE_129, TOKENCHECK_E_EMAIL);
}

static void t_a_common_name_with_a_space_control_or_non_ascii_byte_is_email(ctest_t *t) {
    check_refused_without_identity(t, TKFX_SERVICE_SPACE, TOKENCHECK_E_EMAIL);
    check_refused_without_identity(t, TKFX_SERVICE_TAB, TOKENCHECK_E_EMAIL);
    check_refused_without_identity(t, TKFX_SERVICE_NUL, TOKENCHECK_E_EMAIL);
    check_refused_without_identity(t, TKFX_SERVICE_DEL, TOKENCHECK_E_EMAIL);
    check_refused_without_identity(t, TKFX_SERVICE_UTF8, TOKENCHECK_E_EMAIL);
}

static void t_a_service_token_meets_every_earlier_check(ctest_t *t) {
    keywire_store_t *keys = tkfx_keys();
    check_refused_without_identity(t, TKFX_SERVICE_FORGED, TOKENCHECK_E_SIGNATURE);
    check_refused_without_identity(t, TKFX_SERVICE_ISS_OTHER, TOKENCHECK_E_ISSUER);
    check_refused_without_identity(t, TKFX_SERVICE_AUD_OTHER, TOKENCHECK_E_AUDIENCE);
    check_refused_without_identity(t, TKFX_SERVICE_EXP_STRING, TOKENCHECK_E_TIMES);
    CHECK_EQ_I64(t, tkfx_check_at(TKFX_OK_SERVICE, TKFX_EXP + TOKENCHECK_SKEW_S), TOKENCHECK_E_EXPIRED);
    CHECK_EQ_U64(t, tkfx_result()->client_id_len, 0);
    CHECK_EQ_I64(t, tkfx_check_at(TKFX_OK_SERVICE, 0), TOKENCHECK_E_CLOCK);
    keys->n_keys = 0;
    check_refused_without_identity(t, TKFX_OK_SERVICE, TOKENCHECK_E_NO_KEYS);
    keys->n_keys = TKFX_KEY_LONG + 1;
    check_passes_as_service(t, TKFX_OK_SERVICE);
}

static void t_the_service_result_holds_nothing_but_kid_times_and_client_id(ctest_t *t) {
    const tokencheck_result_t *out = tkfx_result();
    static tokencheck_result_t expected;
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_OK_SERVICE), TOKENCHECK_OK);
    memset(&expected, 0, sizeof expected);
    expected.exp_utc = TKFX_EXP;
    expected.times = TOKENCHECK_HAS_EXP;
    expected.kid_len = (uint8_t)strlen(tkfx_kid_2048);
    memcpy(expected.kid, tkfx_kid_2048, expected.kid_len);
    expected.identity = TOKENCHECK_IDENTITY_SERVICE;
    expected.client_id_len = (uint8_t)strlen(tkfx_client_id);
    memcpy(expected.client_id, tkfx_client_id, expected.client_id_len);
    CHECK_EQ_MEM(t, out, sizeof *out, &expected, sizeof expected);
    CHECK(t, tkfx_scratch_wiped());
}

CTEST_SUITE("tokencheck_identity",
            {"a_service_token_without_email_passes_as_its_client_id",
             t_a_service_token_without_email_passes_as_its_client_id},
            {"a_service_token_with_aud_as_a_string_passes", t_a_service_token_with_aud_as_a_string_passes},
            {"a_client_id_of_128_bytes_is_the_longest_kept", t_a_client_id_of_128_bytes_is_the_longest_kept},
            {"an_email_token_reports_the_email_identity", t_an_email_token_reports_the_email_identity},
            {"a_token_with_email_and_common_name_is_the_person", t_a_token_with_email_and_common_name_is_the_person},
            {"a_bad_email_is_never_rescued_by_a_common_name", t_a_bad_email_is_never_rescued_by_a_common_name},
            {"a_token_with_neither_email_nor_common_name_is_email",
             t_a_token_with_neither_email_nor_common_name_is_email},
            {"a_common_name_twice_or_not_a_string_is_email", t_a_common_name_twice_or_not_a_string_is_email},
            {"a_common_name_empty_or_of_129_bytes_is_email", t_a_common_name_empty_or_of_129_bytes_is_email},
            {"a_common_name_with_a_space_control_or_non_ascii_byte_is_email",
             t_a_common_name_with_a_space_control_or_non_ascii_byte_is_email},
            {"a_service_token_meets_every_earlier_check", t_a_service_token_meets_every_earlier_check},
            {"the_service_result_holds_nothing_but_kid_times_and_client_id",
             t_the_service_result_holds_nothing_but_kid_times_and_client_id})
