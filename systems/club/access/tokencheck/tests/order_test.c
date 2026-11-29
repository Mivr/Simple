#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/access/tokencheck/tests/tkfx.h"

static _Alignas(16) uint8_t g_scratch[TOKENCHECK_SCRATCH_BYTES];
static tokencheck_result_t g_out;

static tokencheck_verdict_t run_with(const keywire_store_t *keys, const tokencheck_config_t *config, void *scratch,
                                     size_t scratch_cap, tokencheck_result_t *out) {
    return tokencheck_run(tkfx_token(TKFX_OK_2048), keys, TKFX_NOW, config, scratch, scratch_cap, out);
}

static void t_0a_a_null_out_keys_config_or_scratch_is_arg(ctest_t *t) {
    const keywire_store_t *keys = tkfx_keys();
    const tokencheck_config_t *config = tkfx_config();
    CHECK_EQ_I64(t, run_with(keys, config, g_scratch, sizeof g_scratch, NULL), TOKENCHECK_E_ARG);
    CHECK_EQ_I64(t, run_with(NULL, config, g_scratch, sizeof g_scratch, &g_out), TOKENCHECK_E_ARG);
    CHECK_EQ_I64(t, run_with(keys, NULL, g_scratch, sizeof g_scratch, &g_out), TOKENCHECK_E_ARG);
    CHECK_EQ_I64(t, run_with(keys, config, NULL, sizeof g_scratch, &g_out), TOKENCHECK_E_ARG);
    CHECK_EQ_I64(t, run_with(keys, config, g_scratch, sizeof g_scratch, &g_out), TOKENCHECK_OK);
}

static void t_0a_scratch_one_byte_short_is_arg(ctest_t *t) {
    CHECK_EQ_I64(t, run_with(tkfx_keys(), tkfx_config(), g_scratch, TOKENCHECK_SCRATCH_BYTES - 1, &g_out),
                 TOKENCHECK_E_ARG);
    CHECK_EQ_I64(t, run_with(tkfx_keys(), tkfx_config(), g_scratch, 0, &g_out), TOKENCHECK_E_ARG);
}

static void t_0a_a_config_that_config_ok_refuses_is_arg(ctest_t *t) {
    tokencheck_config_t config = *tkfx_config();
    config.audience = tkfx_view("");
    CHECK_EQ_I64(t, run_with(tkfx_keys(), &config, g_scratch, sizeof g_scratch, &g_out), TOKENCHECK_E_ARG);
    config = *tkfx_config();
    config.issuer = tkfx_view("http://club-team.example.net");
    CHECK_EQ_I64(t, run_with(tkfx_keys(), &config, g_scratch, sizeof g_scratch, &g_out), TOKENCHECK_E_ARG);
}

static void t_0a_arg_comes_before_the_clock(ctest_t *t) {
    CHECK_EQ_I64(t, tokencheck_run(tkfx_view("x"), NULL, 0, tkfx_config(), g_scratch, sizeof g_scratch, &g_out),
                 TOKENCHECK_E_ARG);
}

static void t_0b_an_unsynced_clock_is_clock_before_any_token_byte(ctest_t *t) {
    CHECK_EQ_I64(t, tkfx_check_at(TKFX_OK_2048, 0), TOKENCHECK_E_CLOCK);
    CHECK_EQ_I64(t, tkfx_check_at(TKFX_OK_2048, -1), TOKENCHECK_E_CLOCK);
    CHECK_EQ_I64(t, tkfx_check_at(TKFX_OK_2048, INT64_MIN), TOKENCHECK_E_CLOCK);
    CHECK_EQ_I64(t, tkfx_check(tkfx_view("not a token"), 0), TOKENCHECK_E_CLOCK);
    CHECK_EQ_I64(t, tkfx_check((core_str_t){NULL, 0}, 0), TOKENCHECK_E_CLOCK);
    CHECK_EQ_I64(t, tkfx_check_at(TKFX_OK_2048, 1), TOKENCHECK_E_NOT_YET);
}

static void t_1_shape_comes_before_alg(ctest_t *t) {
    tkfx_begin(TKFX_ALG_NONE);
    tkfx_append(tkfx_view("="));
    CHECK_EQ_I64(t, tkfx_check_edit(), TOKENCHECK_E_SHAPE);
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_ALG_NONE_EMPTY), TOKENCHECK_E_SHAPE);
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_ALG_NONE), TOKENCHECK_E_ALG);
}

static void t_2_alg_comes_before_the_keys(ctest_t *t) {
    tkfx_keys()->n_keys = 0;
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_ALG_HS256_N), TOKENCHECK_E_ALG);
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_OK_2048), TOKENCHECK_E_NO_KEYS);
}

static void t_3_no_keys_comes_before_the_kid(ctest_t *t) {
    tkfx_keys()->fetched_utc = 0;
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_KID_SPACE), TOKENCHECK_E_NO_KEYS);
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_KID_MISSING), TOKENCHECK_E_NO_KEYS);
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_KID_UNKNOWN_BAD_ISS), TOKENCHECK_E_NO_KEYS);
}

static void t_4a_a_bad_kid_comes_before_the_lookup(ctest_t *t) {
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_KID_SPACE), TOKENCHECK_E_KID_BAD);
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_KID_129), TOKENCHECK_E_KID_BAD);
}

static void t_4b_an_unknown_kid_with_a_bad_issuer_is_kid_unknown(ctest_t *t) {
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_KID_UNKNOWN_BAD_ISS), TOKENCHECK_E_KID_UNKNOWN);
    CHECK_EQ_STR(t, tkfx_result()->kid, "0e0e0e0e");
}

static void t_5_a_bad_signature_over_a_payload_that_is_not_json_is_signature(ctest_t *t) {
    tkfx_begin(TKFX_PAYLOAD_NOT_JSON);
    tkfx_replace(TKFX_SIGNATURE, tkfx_segment(TKFX_OK_2048, TKFX_SIGNATURE));
    CHECK_EQ_I64(t, tkfx_check_edit(), TOKENCHECK_E_SIGNATURE);
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_PAYLOAD_NOT_JSON), TOKENCHECK_E_SHAPE);
}

static void t_6_a_signed_payload_that_is_not_one_json_object_is_shape(ctest_t *t) {
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_PAYLOAD_NOT_JSON), TOKENCHECK_E_SHAPE);
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_PAYLOAD_ARRAY), TOKENCHECK_E_SHAPE);
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_PAYLOAD_TRAILING), TOKENCHECK_E_SHAPE);
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_PAYLOAD_BAD_B64), TOKENCHECK_E_SHAPE);
}

static void t_6_the_issuer_comes_before_the_audience(ctest_t *t) {
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_ISS_SLASH), TOKENCHECK_E_ISSUER);
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_AUD_MISSING), TOKENCHECK_E_AUDIENCE);
}

static void t_7_the_audience_comes_before_the_times(ctest_t *t) {
    CHECK_EQ_I64(t, tkfx_check_at(TKFX_AUD_OTHER, TKFX_EXP + TOKENCHECK_SKEW_S), TOKENCHECK_E_AUDIENCE);
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_EXP_MISSING), TOKENCHECK_E_TIMES);
}

static void t_8_the_times_come_before_the_email(ctest_t *t) {
    CHECK_EQ_I64(t, tkfx_check_at(TKFX_EMAIL_MISSING, TKFX_EXP + TOKENCHECK_SKEW_S), TOKENCHECK_E_EXPIRED);
    CHECK_EQ_I64(t, tkfx_check_at(TKFX_EMAIL_MISSING, TKFX_NBF - TOKENCHECK_SKEW_S - 1), TOKENCHECK_E_NOT_YET);
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_EMAIL_MISSING), TOKENCHECK_E_EMAIL);
}

static void t_8_a_malformed_nbf_comes_before_expiry(ctest_t *t) {
    CHECK_EQ_I64(t, tkfx_check_at(TKFX_NBF_STRING, TKFX_EXP + TOKENCHECK_SKEW_S), TOKENCHECK_E_TIMES);
}

static void t_9_a_token_that_passes_every_step_is_ok(ctest_t *t) {
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_OK_2048), TOKENCHECK_OK);
    CHECK(t, memcmp(tkfx_result()->email, tkfx_email, strlen(tkfx_email) + 1) == 0);
}

CTEST_SUITE("tokencheck_order", {"0a_a_null_out_keys_config_or_scratch_is_arg", t_0a_a_null_out_keys_config_or_scratch_is_arg},
            {"0a_scratch_one_byte_short_is_arg", t_0a_scratch_one_byte_short_is_arg},
            {"0a_a_config_that_config_ok_refuses_is_arg", t_0a_a_config_that_config_ok_refuses_is_arg},
            {"0a_arg_comes_before_the_clock", t_0a_arg_comes_before_the_clock},
            {"0b_an_unsynced_clock_is_clock_before_any_token_byte", t_0b_an_unsynced_clock_is_clock_before_any_token_byte},
            {"1_shape_comes_before_alg", t_1_shape_comes_before_alg},
            {"2_alg_comes_before_the_keys", t_2_alg_comes_before_the_keys},
            {"3_no_keys_comes_before_the_kid", t_3_no_keys_comes_before_the_kid},
            {"4a_a_bad_kid_comes_before_the_lookup", t_4a_a_bad_kid_comes_before_the_lookup},
            {"4b_an_unknown_kid_with_a_bad_issuer_is_kid_unknown", t_4b_an_unknown_kid_with_a_bad_issuer_is_kid_unknown},
            {"5_a_bad_signature_over_a_payload_that_is_not_json_is_signature",
             t_5_a_bad_signature_over_a_payload_that_is_not_json_is_signature},
            {"6_a_signed_payload_that_is_not_one_json_object_is_shape",
             t_6_a_signed_payload_that_is_not_one_json_object_is_shape},
            {"6_the_issuer_comes_before_the_audience", t_6_the_issuer_comes_before_the_audience},
            {"7_the_audience_comes_before_the_times", t_7_the_audience_comes_before_the_times},
            {"8_the_times_come_before_the_email", t_8_the_times_come_before_the_email},
            {"8_a_malformed_nbf_comes_before_expiry", t_8_a_malformed_nbf_comes_before_expiry},
            {"9_a_token_that_passes_every_step_is_ok", t_9_a_token_that_passes_every_step_is_ok})
