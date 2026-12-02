#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/tokencheck/tests/edgefx.h"

static _Alignas(16) uint8_t g_scratch[EDGETOKEN_SCRATCH_BYTES];
static edgetoken_result_t g_out;

static edgetoken_input_t good_input(void) {
    edgetoken_input_t input = {edgefx_token(EDGEFX_OK_2048), edgefx_keys(), edgefx_config(), EDGEFX_NOW};
    return input;
}

static edgetoken_verdict_t run_with(const edgetoken_input_t *input, size_t scratch_cap, edgetoken_result_t *out) {
    return edgetoken_run(input, g_scratch, scratch_cap, out);
}

static void t_0a_a_null_input_keys_config_scratch_or_out_is_arg(ctest_t *test) {
    edgetoken_input_t input = good_input();
    CHECK_EQ_I64(test, run_with(NULL, sizeof g_scratch, &g_out), EDGETOKEN_E_ARG);
    CHECK_EQ_I64(test, run_with(&input, sizeof g_scratch, NULL), EDGETOKEN_E_ARG);
    CHECK_EQ_I64(test, edgetoken_run(&input, NULL, sizeof g_scratch, &g_out), EDGETOKEN_E_ARG);
    input.keys = NULL;
    CHECK_EQ_I64(test, run_with(&input, sizeof g_scratch, &g_out), EDGETOKEN_E_ARG);
    input = good_input();
    input.config = NULL;
    CHECK_EQ_I64(test, run_with(&input, sizeof g_scratch, &g_out), EDGETOKEN_E_ARG);
    input = good_input();
    CHECK_EQ_I64(test, run_with(&input, sizeof g_scratch, &g_out), EDGETOKEN_OK);
}

static void t_0a_scratch_one_byte_short_is_arg(ctest_t *test) {
    edgetoken_input_t input = good_input();
    CHECK_EQ_I64(test, run_with(&input, EDGETOKEN_SCRATCH_BYTES - 1, &g_out), EDGETOKEN_E_ARG);
    CHECK_EQ_I64(test, run_with(&input, 0, &g_out), EDGETOKEN_E_ARG);
}

static void t_0a_a_config_that_config_ok_refuses_is_arg(ctest_t *test) {
    edgetoken_config_t config = *edgefx_config();
    edgetoken_input_t input = good_input();
    input.config = &config;
    config.audience = edgefx_view("");
    CHECK_EQ_I64(test, run_with(&input, sizeof g_scratch, &g_out), EDGETOKEN_E_ARG);
    config = *edgefx_config();
    config.issuer = edgefx_view("http://club-team.example.net");
    CHECK_EQ_I64(test, run_with(&input, sizeof g_scratch, &g_out), EDGETOKEN_E_ARG);
}

static void t_0a_arg_comes_before_the_clock(ctest_t *test) {
    edgetoken_input_t input = {edgefx_view("x"), NULL, edgefx_config(), 0};
    CHECK_EQ_I64(test, run_with(&input, sizeof g_scratch, &g_out), EDGETOKEN_E_ARG);
}

static void t_0b_an_unsynced_clock_is_clock_before_any_token_byte(ctest_t *test) {
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_2048, 0), EDGETOKEN_E_CLOCK);
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_2048, -1), EDGETOKEN_E_CLOCK);
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_2048, INT64_MIN), EDGETOKEN_E_CLOCK);
    CHECK_EQ_I64(test, edgefx_check(edgefx_view("not a token"), 0), EDGETOKEN_E_CLOCK);
    CHECK_EQ_I64(test, edgefx_check((core_str_t){NULL, 0}, 0), EDGETOKEN_E_CLOCK);
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_2048, 1), EDGETOKEN_E_NOT_YET);
}

static void t_1_shape_comes_before_alg(ctest_t *test) {
    edgefx_begin(EDGEFX_ALG_NONE);
    edgefx_append(edgefx_view("="));
    CHECK_EQ_I64(test, edgefx_check_edit(), EDGETOKEN_E_SHAPE);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_ALG_NONE_EMPTY), EDGETOKEN_E_SHAPE);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_ALG_NONE), EDGETOKEN_E_ALG);
}

static void t_2_alg_comes_before_the_keys(ctest_t *test) {
    edgefx_keys()->store.n_keys = 0;
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_ALG_HS256_N), EDGETOKEN_E_ALG);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_NO_KEYS);
}

static void t_3_no_keys_comes_before_the_kid(ctest_t *test) {
    edgefx_keys()->store.fetched_utc = 0;
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_KID_SPACE), EDGETOKEN_E_NO_KEYS);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_KID_MISSING), EDGETOKEN_E_NO_KEYS);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_KID_UNKNOWN_BAD_ISS), EDGETOKEN_E_NO_KEYS);
}

static void t_3_keys_of_another_issuer_come_before_the_kid(ctest_t *test) {
    edgefx_keys()->issuer[0] = 'k';
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_ALG_NONE), EDGETOKEN_E_ALG);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_KID_SPACE), EDGETOKEN_E_NO_KEYS);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_KID_UNKNOWN_BAD_ISS), EDGETOKEN_E_NO_KEYS);
}

static void t_4_a_bad_kid_comes_before_the_lookup(ctest_t *test) {
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_KID_SPACE), EDGETOKEN_E_KID_BAD);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_KID_129), EDGETOKEN_E_KID_BAD);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_KID_UNKNOWN_BAD_ISS), EDGETOKEN_E_KID_UNKNOWN);
    CHECK_EQ_STR(test, edgefx_result()->kid, "0e0e0e0e");
}

static void t_5_a_bad_signature_comes_before_the_payload(ctest_t *test) {
    edgefx_begin(EDGEFX_PAYLOAD_NOT_JSON);
    edgefx_replace(EDGEFX_SIGNATURE, edgefx_segment(EDGEFX_OK_2048, EDGEFX_SIGNATURE));
    CHECK_EQ_I64(test, edgefx_check_edit(), EDGETOKEN_E_SIGNATURE);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_PAYLOAD_NOT_JSON), EDGETOKEN_E_SHAPE);
}

static void t_6_to_9_issuer_audience_times_email_in_this_order(ctest_t *test) {
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_ISS_SLASH), EDGETOKEN_E_ISSUER);
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_AUD_OTHER, EDGEFX_EXP + EDGETOKEN_SKEW_S), EDGETOKEN_E_AUDIENCE);
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_EMAIL_MISSING, EDGEFX_EXP + EDGETOKEN_SKEW_S), EDGETOKEN_E_EXPIRED);
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_EMAIL_MISSING, EDGEFX_NBF - EDGETOKEN_SKEW_S - 1), EDGETOKEN_E_NOT_YET);
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_NBF_STRING, EDGEFX_EXP + EDGETOKEN_SKEW_S), EDGETOKEN_E_TIMES);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_EMAIL_MISSING), EDGETOKEN_E_EMAIL);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_OK);
}

CTEST_SUITE("edgetoken_order",
            {"0a_a_null_input_keys_config_scratch_or_out_is_arg", t_0a_a_null_input_keys_config_scratch_or_out_is_arg},
            {"0a_scratch_one_byte_short_is_arg", t_0a_scratch_one_byte_short_is_arg},
            {"0a_a_config_that_config_ok_refuses_is_arg", t_0a_a_config_that_config_ok_refuses_is_arg},
            {"0a_arg_comes_before_the_clock", t_0a_arg_comes_before_the_clock},
            {"0b_an_unsynced_clock_is_clock_before_any_token_byte",
             t_0b_an_unsynced_clock_is_clock_before_any_token_byte},
            {"1_shape_comes_before_alg", t_1_shape_comes_before_alg},
            {"2_alg_comes_before_the_keys", t_2_alg_comes_before_the_keys},
            {"3_no_keys_comes_before_the_kid", t_3_no_keys_comes_before_the_kid},
            {"3_keys_of_another_issuer_come_before_the_kid", t_3_keys_of_another_issuer_come_before_the_kid},
            {"4_a_bad_kid_comes_before_the_lookup", t_4_a_bad_kid_comes_before_the_lookup},
            {"5_a_bad_signature_comes_before_the_payload", t_5_a_bad_signature_comes_before_the_payload},
            {"6_to_9_issuer_audience_times_email_in_this_order", t_6_to_9_issuer_audience_times_email_in_this_order})
