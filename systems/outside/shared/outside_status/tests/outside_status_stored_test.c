#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/shared/outside_status/tests/outside_status_bench.h"

enum { CALL = 11, START_S = BENCH_NOW_S, END_S = BENCH_NOW_S + 8 };

static outside_status_status image;

static void t_an_ended_for_a_call_not_open_changes_nothing(ctest_t *test) {
    outside_status_bench_result other = outside_status_bench_done(CALL + 1, OUTCALL_OUTCOME_TIMEOUT, END_S);
    outside_status_bench_result none = outside_status_bench_done(CALL, OUTCALL_OUTCOME_TIMEOUT, END_S);
    CHECK(test, outside_status_bench_reset());
    CHECK(test, outside_status_bench_end(OUTSIDE_STATUS_ICASH, &none));
    CHECK_EQ_I64(test, outside_status_bench_adapter(OUTSIDE_STATUS_ICASH)->last_failure_s, 0);
    CHECK(test, outside_status_bench_start(OUTSIDE_STATUS_ICASH, CALL, START_S));
    CHECK(test, outside_status_bench_end(OUTSIDE_STATUS_ICASH, &other));
    CHECK_EQ_U64(test, outside_status_bench_adapter(OUTSIDE_STATUS_ICASH)->call, CALL);
    CHECK_EQ_I64(test, outside_status_bench_adapter(OUTSIDE_STATUS_ICASH)->last_failure_s, 0);
}

static void t_a_second_ended_for_the_same_call_changes_nothing(ctest_t *test) {
    outside_status_bench_result first = outside_status_bench_done(CALL, OUTCALL_OUTCOME_TIMEOUT, END_S);
    outside_status_bench_result second = outside_status_bench_done(CALL, OUTCALL_OUTCOME_OK, END_S + 5);
    CHECK(test, outside_status_bench_reset());
    CHECK(test, outside_status_bench_start(OUTSIDE_STATUS_VIVA, CALL, START_S));
    CHECK(test, outside_status_bench_end(OUTSIDE_STATUS_VIVA, &first));
    CHECK(test, outside_status_bench_end(OUTSIDE_STATUS_VIVA, &second));
    CHECK_EQ_I64(test, outside_status_bench_adapter(OUTSIDE_STATUS_VIVA)->last_ok_s, 0);
    CHECK_EQ_I64(test, outside_status_bench_adapter(OUTSIDE_STATUS_VIVA)->last_failure_s, END_S);
}

static void t_call_zero_never_opens_and_never_closes(ctest_t *test) {
    outside_status_bench_result end = outside_status_bench_done(0, OUTCALL_OUTCOME_OK, END_S);
    CHECK(test, outside_status_bench_reset());
    CHECK(test, outside_status_bench_start(OUTSIDE_STATUS_D1, 0, START_S));
    CHECK_EQ_U64(test, outside_status_bench_adapter(OUTSIDE_STATUS_D1)->call, 0);
    end.answer = D1_DONE_ROWS;
    end.operation = D1_OP_EVENTS;
    CHECK(test, outside_status_bench_end(OUTSIDE_STATUS_D1, &end));
    CHECK_EQ_I64(test, outside_status_bench_adapter(OUTSIDE_STATUS_D1)->last_ok_s, 0);
}

static void t_a_new_started_replaces_the_open_call(ctest_t *test) {
    CHECK(test, outside_status_bench_reset());
    CHECK(test, outside_status_bench_start(OUTSIDE_STATUS_ICASH, CALL, START_S));
    CHECK(test, outside_status_bench_start(OUTSIDE_STATUS_ICASH, CALL + 1, START_S + 3));
    CHECK_EQ_U64(test, outside_status_bench_adapter(OUTSIDE_STATUS_ICASH)->call, CALL + 1);
    CHECK_EQ_I64(test, outside_status_bench_adapter(OUTSIDE_STATUS_ICASH)->started_s, START_S + 3);
}

static void t_an_ended_of_unknown_time_takes_the_time_of_its_started(ctest_t *test) {
    outside_status_bench_result end = outside_status_bench_done(CALL, OUTCALL_OUTCOME_TIMEOUT, 0);
    end.time_us = INT64_MIN;
    CHECK(test, outside_status_bench_reset());
    CHECK(test, outside_status_bench_start(OUTSIDE_STATUS_ICASH, CALL, START_S));
    CHECK(test, outside_status_bench_end(OUTSIDE_STATUS_ICASH, &end));
    CHECK_EQ_I64(test, outside_status_bench_adapter(OUTSIDE_STATUS_ICASH)->last_failure_s, START_S);
}

static void t_a_started_and_an_ended_of_unknown_time_give_time_zero(ctest_t *test) {
    outside_status_bench_result end = outside_status_bench_done(CALL, OUTCALL_OUTCOME_TIMEOUT, 0);
    outside_status_bench_sample sample;
    end.time_us = INT64_MIN;
    outside_status_bench_start_sample(OUTSIDE_STATUS_VIVA, CALL, &sample);
    CHECK(test, outside_status_bench_reset());
    CHECK_EQ_U64(test, outside_status_bench_fold_at(sample.kind, sample.bytes, sample.length, INT64_MIN), EVTEST_OK);
    CHECK_EQ_I64(test, outside_status_bench_adapter(OUTSIDE_STATUS_VIVA)->started_s, 0);
    CHECK(test, outside_status_bench_end(OUTSIDE_STATUS_VIVA, &end));
    CHECK_EQ_I64(test, outside_status_bench_adapter(OUTSIDE_STATUS_VIVA)->last_failure_s, 0);
    CHECK_EQ_U64(test, outside_status_bench_adapter(OUTSIDE_STATUS_VIVA)->call, 0);
}

static void t_the_time_of_the_head_is_kept_in_whole_seconds_at_the_extremes(ctest_t *test) {
    const int64_t extremes[] = {INT64_MAX, INT64_MIN + 1, 0, -1};
    for (unsigned index = 0; index < sizeof extremes / sizeof extremes[0]; index++) {
        outside_status_bench_result end = outside_status_bench_done(CALL, OUTCALL_OUTCOME_TIMEOUT, 0);
        end.time_us = extremes[index];
        CHECK(test, outside_status_bench_reset());
        CHECK(test, outside_status_bench_start(OUTSIDE_STATUS_ACCESS, CALL, START_S));
        CHECK(test, outside_status_bench_end(OUTSIDE_STATUS_ACCESS, &end));
        CHECK_EQ_I64(test, outside_status_bench_adapter(OUTSIDE_STATUS_ACCESS)->last_failure_s, extremes[index] / BENCH_MICROSECONDS);
    }
}

static void t_a_phase_outside_one_and_two_changes_nothing(ctest_t *test) {
    const uint8_t phases[] = {0, 3, 255};
    for (unsigned index = 0; index < sizeof phases; index++) {
        signin_fetch_status status = {.call = CALL, .phase = phases[index], .outcome = OUTCALL_OUTCOME_OK};
        CHECK(test, outside_status_bench_reset());
        CHECK(test, outside_status_bench_start(OUTSIDE_STATUS_ACCESS, CALL, START_S));
        CHECK_EQ_U64(test, outside_status_bench_fold_at(SYNC_SIGNIN_FETCH_STATUS, &status, sizeof status, 1), EVTEST_OK);
        CHECK_EQ_U64(test, outside_status_bench_adapter(OUTSIDE_STATUS_ACCESS)->call, CALL);
        CHECK_EQ_I64(test, outside_status_bench_adapter(OUTSIDE_STATUS_ACCESS)->started_s, START_S);
        CHECK_EQ_I64(test, outside_status_bench_adapter(OUTSIDE_STATUS_ACCESS)->last_ok_s, 0);
    }
}

static void t_skipped_saturates_and_never_wraps(ctest_t *test) {
    outside_status_bench_result end = outside_status_bench_done(CALL, OUTCALL_OUTCOME_OK, END_S);
    outside_status_line line;
    memset(&image, 0, sizeof image);
    image.adapters[OUTSIDE_STATUS_ICASH].skipped = UINT32_MAX - 2u;
    end.skipped = UINT32_MAX;
    CHECK(test, outside_status_bench_reset());
    CHECK_EQ_U64(test, outside_status_bench_preset(&image), EVTEST_OK);
    CHECK(test, outside_status_bench_start(OUTSIDE_STATUS_ICASH, CALL, START_S));
    CHECK(test, outside_status_bench_end(OUTSIDE_STATUS_ICASH, &end));
    CHECK_EQ_U64(test, outside_status_bench_adapter(OUTSIDE_STATUS_ICASH)->skipped, UINT32_MAX);
    CHECK(test, outside_status_line_of(outside_status_bench_state(), OUTSIDE_STATUS_ICASH, &line));
    CHECK_EQ_U64(test, line.skipped_records, OUTSIDE_STATUS_SKIPPED_MAX);
}

static void t_the_line_of_a_small_count_is_the_count(ctest_t *test) {
    outside_status_line line;
    memset(&image, 0, sizeof image);
    image.adapters[OUTSIDE_STATUS_VIVA].skipped = OUTSIDE_STATUS_SKIPPED_MAX;
    image.adapters[OUTSIDE_STATUS_D1].skipped = OUTSIDE_STATUS_SKIPPED_MAX - 1u;
    image.adapters[OUTSIDE_STATUS_VIVA].call = 1;
    CHECK(test, outside_status_bench_reset());
    CHECK_EQ_U64(test, outside_status_bench_preset(&image), EVTEST_OK);
    CHECK(test, outside_status_line_of(outside_status_bench_state(), OUTSIDE_STATUS_VIVA, &line));
    CHECK_EQ_U64(test, line.skipped_records, OUTSIDE_STATUS_SKIPPED_MAX);
    CHECK_EQ_U64(test, line.in_flight, 1);
    CHECK(test, outside_status_line_of(outside_status_bench_state(), OUTSIDE_STATUS_D1, &line));
    CHECK_EQ_U64(test, line.skipped_records, OUTSIDE_STATUS_SKIPPED_MAX - 1u);
    CHECK_EQ_U64(test, line.in_flight, 0);
}

static void t_stored_records_with_every_field_extreme_leave_the_state_readable(ctest_t *test) {
    icash_ended ended;
    outside_status_line line;
    memset(&ended, 0xFF, sizeof ended);
    CHECK(test, outside_status_bench_reset());
    CHECK(test, outside_status_bench_start(OUTSIDE_STATUS_ICASH, UINT32_MAX, START_S));
    CHECK_EQ_U64(test, outside_status_bench_fold_at(ICASH_ENDED, &ended, sizeof ended, INT64_MAX), EVTEST_OK);
    CHECK(test, outside_status_line_of(outside_status_bench_state(), OUTSIDE_STATUS_ICASH, &line));
    CHECK_EQ_U64(test, line.in_flight, 0);
    CHECK_EQ_I64(test, line.last_failure_utc, INT64_MAX / BENCH_MICROSECONDS);
    CHECK_EQ_U64(test, line.last_outcome, UINT8_MAX);
}

static void t_a_value_outside_its_range_is_refused_unless_stored(ctest_t *test) {
    signin_fetch_status status = {.call = CALL, .phase = SIGNIN_ENDED, .outcome = OUTCALL_OUTCOME_MAX + 1};
    CHECK(test, outside_status_bench_reset());
    CHECK_EQ_U64(test, outside_status_bench_fold_checked(SYNC_SIGNIN_FETCH_STATUS, &status, sizeof status), EVTEST_INVALID);
    CHECK_EQ_U64(test, outside_status_bench_fold_at(SYNC_SIGNIN_FETCH_STATUS, &status, sizeof status, 1), EVTEST_OK);
}

CTEST_SUITE("outside_status_stored",
    {"an_ended_for_a_call_not_open_changes_nothing", t_an_ended_for_a_call_not_open_changes_nothing},
    {"a_second_ended_for_the_same_call_changes_nothing", t_a_second_ended_for_the_same_call_changes_nothing},
    {"call_zero_never_opens_and_never_closes", t_call_zero_never_opens_and_never_closes},
    {"a_new_started_replaces_the_open_call", t_a_new_started_replaces_the_open_call},
    {"an_ended_of_unknown_time_takes_the_time_of_its_started", t_an_ended_of_unknown_time_takes_the_time_of_its_started},
    {"a_started_and_an_ended_of_unknown_time_give_time_zero", t_a_started_and_an_ended_of_unknown_time_give_time_zero},
    {"the_time_of_the_head_is_kept_in_whole_seconds_at_the_extremes",
     t_the_time_of_the_head_is_kept_in_whole_seconds_at_the_extremes},
    {"a_phase_outside_one_and_two_changes_nothing", t_a_phase_outside_one_and_two_changes_nothing},
    {"skipped_saturates_and_never_wraps", t_skipped_saturates_and_never_wraps},
    {"the_line_of_a_small_count_is_the_count", t_the_line_of_a_small_count_is_the_count},
    {"stored_records_with_every_field_extreme_leave_the_state_readable",
     t_stored_records_with_every_field_extreme_leave_the_state_readable},
    {"a_value_outside_its_range_is_refused_unless_stored", t_a_value_outside_its_range_is_refused_unless_stored})
