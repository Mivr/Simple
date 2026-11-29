#include "ctest/ctest.h"
#include "systems/club/access/tokencheck/tests/tkfx.h"

static void t_one_second_before_the_nbf_allowance_is_not_yet(ctest_t *t) {
    CHECK_EQ_I64(t, tkfx_check_at(TKFX_OK_2048, TKFX_NBF - TOKENCHECK_SKEW_S - 1), TOKENCHECK_E_NOT_YET);
    CHECK_EQ_I64(t, tkfx_check_at(TKFX_OK_2048, TKFX_NBF - TOKENCHECK_SKEW_S), TOKENCHECK_OK);
}

static void t_inside_the_allowance_around_nbf_passes(ctest_t *t) {
    CHECK_EQ_I64(t, tkfx_check_at(TKFX_OK_2048, TKFX_NBF - 1), TOKENCHECK_OK);
    CHECK_EQ_I64(t, tkfx_check_at(TKFX_OK_2048, TKFX_NBF), TOKENCHECK_OK);
}

static void t_the_last_second_of_the_exp_allowance_passes(ctest_t *t) {
    CHECK_EQ_I64(t, tkfx_check_at(TKFX_OK_2048, TKFX_EXP), TOKENCHECK_OK);
    CHECK_EQ_I64(t, tkfx_check_at(TKFX_OK_2048, TKFX_EXP + TOKENCHECK_SKEW_S - 1), TOKENCHECK_OK);
}

static void t_the_end_of_the_exp_allowance_is_expired(ctest_t *t) {
    CHECK_EQ_I64(t, tkfx_check_at(TKFX_OK_2048, TKFX_EXP + TOKENCHECK_SKEW_S), TOKENCHECK_E_EXPIRED);
    CHECK_EQ_I64(t, tkfx_check_at(TKFX_OK_2048, TKFX_EXP + TOKENCHECK_SKEW_S + 1), TOKENCHECK_E_EXPIRED);
}

static void t_without_nbf_only_expiry_bounds_the_token(ctest_t *t) {
    CHECK_EQ_I64(t, tkfx_check_at(TKFX_OK_NO_NBF, 1), TOKENCHECK_OK);
    CHECK_EQ_I64(t, tkfx_check_at(TKFX_OK_NO_NBF, TKFX_EXP + TOKENCHECK_SKEW_S), TOKENCHECK_E_EXPIRED);
}

static void t_keys_fetched_86400_seconds_ago_are_used_and_86401_are_stale(ctest_t *t) {
    tkfx_keys()->fetched_utc = TKFX_NOW - TOKENCHECK_KEYS_MAX_AGE_S;
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_OK_2048), TOKENCHECK_OK);
    tkfx_keys()->fetched_utc = TKFX_NOW - TOKENCHECK_KEYS_MAX_AGE_S - 1;
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_OK_2048), TOKENCHECK_E_NO_KEYS);
}

static void t_keys_never_fetched_are_no_keys(ctest_t *t) {
    tkfx_keys()->fetched_utc = 0;
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_OK_2048), TOKENCHECK_E_NO_KEYS);
    tkfx_keys()->fetched_utc = -1;
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_OK_2048), TOKENCHECK_E_NO_KEYS);
    tkfx_keys()->fetched_utc = INT64_MIN;
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_OK_2048), TOKENCHECK_E_NO_KEYS);
}

static void t_a_store_of_no_keys_or_more_than_four_is_no_keys(ctest_t *t) {
    tkfx_keys()->n_keys = 0;
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_OK_2048), TOKENCHECK_E_NO_KEYS);
    tkfx_keys()->n_keys = KEYWIRE_KEYS_CAP + 1;
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_OK_2048), TOKENCHECK_E_NO_KEYS);
    tkfx_keys()->n_keys = KEYWIRE_KEYS_CAP;
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_OK_2048), TOKENCHECK_OK);
    tkfx_keys()->n_keys = 1;
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_OK_2048), TOKENCHECK_OK);
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_OK_4096), TOKENCHECK_E_KID_UNKNOWN);
}

static void t_keys_fetched_after_now_are_used(ctest_t *t) {
    tkfx_keys()->fetched_utc = TKFX_NOW + 3600;
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_OK_2048), TOKENCHECK_OK);
}

static void t_the_times_are_reported_from_step_8_on(ctest_t *t) {
    const tokencheck_result_t *out = tkfx_result();
    CHECK_EQ_I64(t, tkfx_check_at(TKFX_OK_2048, TKFX_EXP + TOKENCHECK_SKEW_S), TOKENCHECK_E_EXPIRED);
    CHECK_EQ_I64(t, out->exp_utc, TKFX_EXP);
    CHECK_EQ_U64(t, out->times, TOKENCHECK_HAS_EXP | TOKENCHECK_HAS_NBF);
    CHECK_EQ_I64(t, tkfx_check_at(TKFX_OK_2048, 1), TOKENCHECK_E_NOT_YET);
    CHECK_EQ_I64(t, out->nbf_utc, TKFX_NBF);
    CHECK_EQ_U64(t, out->times, TOKENCHECK_HAS_EXP | TOKENCHECK_HAS_NBF);
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_NBF_STRING), TOKENCHECK_E_TIMES);
    CHECK_EQ_I64(t, out->exp_utc, TKFX_EXP);
    CHECK_EQ_U64(t, out->times, TOKENCHECK_HAS_EXP);
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_EXP_STRING), TOKENCHECK_E_TIMES);
    CHECK_EQ_I64(t, out->exp_utc, 0);
    CHECK_EQ_U64(t, out->times, 0);
    CHECK_EQ_I64(t, tkfx_check_id(TKFX_AUD_OTHER), TOKENCHECK_E_AUDIENCE);
    CHECK_EQ_U64(t, out->times, 0);
}

CTEST_SUITE("tokencheck_time", {"one_second_before_the_nbf_allowance_is_not_yet", t_one_second_before_the_nbf_allowance_is_not_yet},
            {"inside_the_allowance_around_nbf_passes", t_inside_the_allowance_around_nbf_passes},
            {"the_last_second_of_the_exp_allowance_passes", t_the_last_second_of_the_exp_allowance_passes},
            {"the_end_of_the_exp_allowance_is_expired", t_the_end_of_the_exp_allowance_is_expired},
            {"without_nbf_only_expiry_bounds_the_token", t_without_nbf_only_expiry_bounds_the_token},
            {"keys_fetched_86400_seconds_ago_are_used_and_86401_are_stale",
             t_keys_fetched_86400_seconds_ago_are_used_and_86401_are_stale},
            {"keys_never_fetched_are_no_keys", t_keys_never_fetched_are_no_keys},
            {"a_store_of_no_keys_or_more_than_four_is_no_keys", t_a_store_of_no_keys_or_more_than_four_is_no_keys},
            {"keys_fetched_after_now_are_used", t_keys_fetched_after_now_are_used},
            {"the_times_are_reported_from_step_8_on", t_the_times_are_reported_from_step_8_on})
