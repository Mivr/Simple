#include "ctest/ctest.h"
#include "lib/edge/tokencheck/tests/edgefx.h"

static void set_fetched(int64_t fetched_utc) { edgefx_keys()->store.fetched_utc = fetched_utc; }

static void set_age(uint8_t age_known, uint32_t age_s) {
    edgefx_keys()->age_known = age_known;
    edgefx_keys()->age_s = age_s;
}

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
    set_age(1, 1);
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_FAR_TIMES, INT64_MAX), EDGETOKEN_OK);
}

static void t_a_wall_clock_set_back_does_not_keep_old_keys_trusted(ctest_t *test) {
    set_fetched(EDGEFX_NOW);
    set_age(1, EDGETOKEN_KEYS_MAX_AGE_S);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_NO_KEYS);
    set_fetched(EDGEFX_NOW + EDGETOKEN_KEYS_MAX_AGE_S);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_NO_KEYS);
    set_age(1, EDGEFX_AGE);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_OK);
}

static void t_a_wall_clock_set_forward_does_not_end_trust_early(ctest_t *test) {
    set_fetched(EDGEFX_NOW - 2 * EDGETOKEN_KEYS_MAX_AGE_S);
    set_age(1, 10);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_OK);
    set_fetched(1);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_OK);
}

static void t_keys_of_age_86399_are_trusted(ctest_t *test) {
    set_age(1, EDGETOKEN_KEYS_MAX_AGE_S - 1);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_OK);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_4096), EDGETOKEN_OK);
    set_age(1, 0);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_OK);
}

static void t_keys_of_age_86400_are_not_trusted(ctest_t *test) {
    set_age(1, EDGETOKEN_KEYS_MAX_AGE_S);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_NO_KEYS);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_KID_UNKNOWN_BAD_ISS), EDGETOKEN_E_NO_KEYS);
    set_age(1, EDGETOKEN_KEYS_MAX_AGE_S + 1);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_NO_KEYS);
    set_age(1, UINT32_MAX);
    CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_NO_KEYS);
}

static void t_keys_of_unknown_age_are_never_trusted(ctest_t *test) {
    static const uint8_t unknown[] = {0, 2, 0x80, UINT8_MAX};
    set_fetched(EDGEFX_NOW);
    for (size_t index = 0; index < sizeof unknown; index++) {
        set_age(unknown[index], 0);
        CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_E_NO_KEYS);
        CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_NO_NBF, 1), EDGETOKEN_E_NO_KEYS);
    }
}

static void t_a_fetch_time_of_zero_or_below_is_not_read(ctest_t *test) {
    static const int64_t fetched[] = {0, -1, INT64_MIN, 1};
    for (size_t index = 0; index < sizeof fetched / sizeof fetched[0]; index++) {
        set_fetched(fetched[index]);
        CHECK_EQ_I64(test, edgefx_check_id(EDGEFX_OK_2048), EDGETOKEN_OK);
        CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_2048, EDGETOKEN_KEYS_MAX_AGE_S + 2), EDGETOKEN_E_NOT_YET);
    }
}

static void t_exp_and_nbf_still_follow_the_wall_clock(ctest_t *test) {
    set_age(1, 0);
    set_fetched(EDGEFX_NOW);
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_2048, EDGEFX_EXP + EDGETOKEN_SKEW_S), EDGETOKEN_E_EXPIRED);
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_2048, EDGEFX_NBF - EDGETOKEN_SKEW_S - 1), EDGETOKEN_E_NOT_YET);
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_2048, EDGEFX_EXP + EDGETOKEN_SKEW_S - 1), EDGETOKEN_OK);
    set_age(1, EDGETOKEN_KEYS_MAX_AGE_S - 1);
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_2048, EDGEFX_EXP + EDGETOKEN_SKEW_S), EDGETOKEN_E_EXPIRED);
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_2048, EDGEFX_NBF - EDGETOKEN_SKEW_S), EDGETOKEN_OK);
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_2048, 0), EDGETOKEN_E_CLOCK);
}

static void t_keys_fetched_after_now_are_used(ctest_t *test) {
    set_age(1, 0);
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
    set_age(1, UINT32_MAX);
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_FAR_TIMES, INT64_MAX), EDGETOKEN_E_NO_KEYS);
    set_fetched(INT64_MAX);
    set_age(1, 0);
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_FAR_TIMES, 1), EDGETOKEN_OK);
    set_fetched(INT64_MIN);
    set_age(0, 0);
    CHECK_EQ_I64(test, edgefx_check_at(EDGEFX_OK_FAR_TIMES, INT64_MAX), EDGETOKEN_E_NO_KEYS);
    set_fetched(INT64_MAX);
    set_age(1, 0);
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
            {"a_wall_clock_set_back_does_not_keep_old_keys_trusted",
             t_a_wall_clock_set_back_does_not_keep_old_keys_trusted},
            {"a_wall_clock_set_forward_does_not_end_trust_early", t_a_wall_clock_set_forward_does_not_end_trust_early},
            {"keys_of_age_86399_are_trusted", t_keys_of_age_86399_are_trusted},
            {"keys_of_age_86400_are_not_trusted", t_keys_of_age_86400_are_not_trusted},
            {"keys_of_unknown_age_are_never_trusted", t_keys_of_unknown_age_are_never_trusted},
            {"a_fetch_time_of_zero_or_below_is_not_read", t_a_fetch_time_of_zero_or_below_is_not_read},
            {"exp_and_nbf_still_follow_the_wall_clock", t_exp_and_nbf_still_follow_the_wall_clock},
            {"keys_fetched_after_now_are_used", t_keys_fetched_after_now_are_used},
            {"the_key_age_never_overflows_at_the_extremes", t_the_key_age_never_overflows_at_the_extremes},
            {"the_times_are_reported_from_step_8_on", t_the_times_are_reported_from_step_8_on})
