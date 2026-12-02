#include "ctest/ctest.h"
#include "lib/edge/tokencheck/tests/edgefx.h"

static void set_fetched(int64_t fetched_utc) { edgefx_keys()->store.fetched_utc = fetched_utc; }

static void t_one_second_before_the_nbf_allowance_is_not_yet(ctest_t *test) {
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_2048, EDGEFX_NBF - EDGETOKEN_SKEW_S - 1), EDGETOKEN_E_NOT_YET);
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_2048, EDGEFX_NBF - EDGETOKEN_SKEW_S), EDGETOKEN_OK);
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_2048, EDGEFX_NBF - 1), EDGETOKEN_OK);
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_2048, EDGEFX_NBF), EDGETOKEN_OK);
}

static void t_the_last_second_of_the_exp_allowance_passes_the_next_expires(ctest_t *test) {
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_2048, EDGEFX_EXP), EDGETOKEN_OK);
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_2048, EDGEFX_EXP + EDGETOKEN_SKEW_S - 1), EDGETOKEN_OK);
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_2048, EDGEFX_EXP + EDGETOKEN_SKEW_S), EDGETOKEN_E_EXPIRED);
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_2048, EDGEFX_EXP + EDGETOKEN_SKEW_S + 1), EDGETOKEN_E_EXPIRED);
}

static void t_without_nbf_only_expiry_bounds_the_token(ctest_t *test) {
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_NO_NBF, 1), EDGETOKEN_OK);
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_NO_NBF, EDGEFX_EXP + EDGETOKEN_SKEW_S), EDGETOKEN_E_EXPIRED);
}

static void t_far_times_pass_without_overflow(ctest_t *test) {
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_FAR_TIMES, EDGEFX_NOW), EDGETOKEN_OK);
    CHECK_EQ_I64(test, edgefx_result()->exp_utc, INT64_MAX);
    CHECK_EQ_I64(test, edgefx_result()->nbf_utc, INT64_MIN);
    set_fetched(INT64_MAX - 1);
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_FAR_TIMES, INT64_MAX), EDGETOKEN_OK);
}

static void t_keys_fetched_86400_seconds_ago_are_used_and_86401_are_no_keys(ctest_t *test) {
    set_fetched(EDGEFX_NOW - EDGETOKEN_KEYS_MAX_AGE_S);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_OK);
    set_fetched(EDGEFX_NOW - EDGETOKEN_KEYS_MAX_AGE_S - 1);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_NO_KEYS);
}

static void t_keys_fetched_at_zero_or_a_negative_time_are_no_keys(ctest_t *test) {
    set_fetched(0);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_NO_KEYS);
    set_fetched(-1);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_NO_KEYS);
    set_fetched(INT64_MIN);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_NO_KEYS);
    set_fetched(1);
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_2048, EDGETOKEN_KEYS_MAX_AGE_S + 2), EDGETOKEN_E_NO_KEYS);
}

static void t_keys_fetched_after_now_are_used(ctest_t *test) {
    set_fetched(EDGEFX_NOW + 1);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_OK);
    set_fetched(EDGEFX_NOW + EDGETOKEN_KEYS_MAX_AGE_S * 365);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_OK);
    set_fetched(INT64_MAX);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_OK);
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_NO_NBF, 1), EDGETOKEN_OK);
}

static void t_the_key_age_never_overflows_at_the_extremes(ctest_t *test) {
    set_fetched(1);
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_FAR_TIMES, INT64_MAX), EDGETOKEN_E_NO_KEYS);
    set_fetched(INT64_MAX);
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_FAR_TIMES, 1), EDGETOKEN_OK);
    set_fetched(INT64_MIN);
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_FAR_TIMES, INT64_MAX), EDGETOKEN_E_NO_KEYS);
    set_fetched(INT64_MAX);
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_FAR_TIMES, INT64_MAX), EDGETOKEN_OK);
}

static void t_the_times_are_reported_from_step_8_on(ctest_t *test) {
    const edgetoken_result_t *out = edgefx_result();
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_2048, EDGEFX_EXP + EDGETOKEN_SKEW_S), EDGETOKEN_E_EXPIRED);
    CHECK_EQ_I64(test, out->exp_utc, EDGEFX_EXP);
    CHECK_EQ_U64(test, out->times, EDGETOKEN_HAS_EXP | EDGETOKEN_HAS_NBF);
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_2048, EDGEFX_FETCHED), EDGETOKEN_E_NOT_YET);
    CHECK_EQ_I64(test, out->nbf_utc, EDGEFX_NBF);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_NBF_STRING), EDGETOKEN_E_TIMES);
    CHECK_EQ_U64(test, out->times, EDGETOKEN_HAS_EXP);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_EXP_STRING), EDGETOKEN_E_TIMES);
    CHECK_EQ_I64(test, out->exp_utc, 0);
    CHECK_EQ_U64(test, out->times, 0);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_AUD_OTHER), EDGETOKEN_E_AUDIENCE);
    CHECK_EQ_U64(test, out->times, 0);
}

CTEST_SUITE("edgetoken_time",
            {"one_second_before_the_nbf_allowance_is_not_yet", t_one_second_before_the_nbf_allowance_is_not_yet},
            {"the_last_second_of_the_exp_allowance_passes_the_next_expires",
             t_the_last_second_of_the_exp_allowance_passes_the_next_expires},
            {"without_nbf_only_expiry_bounds_the_token", t_without_nbf_only_expiry_bounds_the_token},
            {"far_times_pass_without_overflow", t_far_times_pass_without_overflow},
            {"keys_fetched_86400_seconds_ago_are_used_and_86401_are_no_keys",
             t_keys_fetched_86400_seconds_ago_are_used_and_86401_are_no_keys},
            {"keys_fetched_at_zero_or_a_negative_time_are_no_keys", t_keys_fetched_at_zero_or_a_negative_time_are_no_keys},
            {"keys_fetched_after_now_are_used", t_keys_fetched_after_now_are_used},
            {"the_key_age_never_overflows_at_the_extremes", t_the_key_age_never_overflows_at_the_extremes},
            {"the_times_are_reported_from_step_8_on", t_the_times_are_reported_from_step_8_on})
