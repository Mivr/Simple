#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/tests/call_bench.h"

enum { SYSTEM = 2, SCOPE = 4, NUMBER = 2, RESTART_TIME = 900000 };

static evtest_rc send_with_starts(uint64_t starts) {
    call_request request = call_bench_envelope(SYSTEM, SCOPE, starts);
    request.args_bytes = 2;
    return call_bench_send_stored(&request, "{}", 2);
}

static bool unwrapped_with_starts(uint64_t starts) {
    call_request request = call_bench_envelope(SYSTEM, SCOPE, starts);
    request.args_bytes = 2;
    return call_bench_is_asked(&request, "{}", 2);
}

static bool answers_only_for(uint64_t own, uint64_t starts) {
    if (send_with_starts(starts) != EVTEST_OK) return false;
    return starts == own ? unwrapped_with_starts(starts) : call_bench_silent();
}

static void t_an_envelope_of_the_current_start_is_unwrapped(ctest_t *test) {
    CHECK(test, call_bench_open(NUMBER, SYSTEM, SCOPE));
    CHECK_EQ_I64(test, call_bench_fold_started(6), EVTEST_OK);
    CHECK(test, answers_only_for(6, 6));
}

static void t_an_envelope_of_an_older_start_is_dropped(ctest_t *test) {
    CHECK(test, call_bench_open(NUMBER, SYSTEM, SCOPE));
    CHECK_EQ_I64(test, call_bench_fold_started(6), EVTEST_OK);
    CHECK(test, answers_only_for(6, 5));
    CHECK(test, answers_only_for(6, 1));
    CHECK(test, answers_only_for(6, 0));
}

static void t_an_envelope_of_a_newer_start_is_dropped(ctest_t *test) {
    CHECK(test, call_bench_open(NUMBER, SYSTEM, SCOPE));
    CHECK_EQ_I64(test, call_bench_fold_started(6), EVTEST_OK);
    CHECK(test, answers_only_for(6, 7));
    CHECK(test, answers_only_for(6, UINT64_MAX));
}

static void t_a_restart_takes_the_new_starts_and_drops_the_old_envelope(ctest_t *test) {
    CHECK(test, call_bench_open_stepping(NUMBER, SYSTEM, SCOPE));
    CHECK_EQ_I64(test, evtest_kit_start(call_bench_kit(), 1, 100), EVTEST_OK);
    CHECK(test, answers_only_for(1, 1));
    CHECK_EQ_I64(test, evtest_kit_start(call_bench_kit(), 2, RESTART_TIME), EVTEST_OK);
    CHECK_EQ_U64(test, call_bench_starts(), 2);
    CHECK(test, answers_only_for(2, 1));
    CHECK(test, answers_only_for(2, 2));
}

static void t_a_restart_emits_nothing_and_waits_for_nothing(ctest_t *test) {
    CHECK(test, call_bench_open_stepping(NUMBER, SYSTEM, SCOPE));
    CHECK_EQ_I64(test, evtest_kit_start(call_bench_kit(), 3, RESTART_TIME), EVTEST_OK);
    CHECK(test, call_bench_silent());
    CHECK_EQ_I64(test, evtest_kit_start(call_bench_kit(), 4, RESTART_TIME + 1), EVTEST_OK);
    CHECK(test, call_bench_silent());
}

static void t_before_any_start_only_the_zero_start_is_unwrapped(ctest_t *test) {
    CHECK(test, call_bench_open(NUMBER, SYSTEM, SCOPE));
    CHECK_EQ_U64(test, call_bench_starts(), 0);
    CHECK(test, answers_only_for(0, 0));
    CHECK(test, answers_only_for(0, 1));
}

static void t_the_extreme_stored_starts_are_taken_as_given(ctest_t *test) {
    static const uint64_t extremes[] = {0, 1, INT64_MAX, (uint64_t)INT64_MAX + 1u, UINT64_MAX - 1u, UINT64_MAX};
    CHECK(test, call_bench_open(NUMBER, SYSTEM, SCOPE));
    for (size_t index = 0; index < sizeof extremes / sizeof extremes[0]; index++) {
        CHECK_EQ_I64(test, call_bench_fold_started(extremes[index]), EVTEST_OK);
        CHECK_EQ_U64(test, call_bench_starts(), extremes[index]);
        CHECK(test, answers_only_for(extremes[index], extremes[index]));
        CHECK(test, answers_only_for(extremes[index], extremes[index] + 1u));
        CHECK(test, answers_only_for(extremes[index], extremes[index] - 1u));
    }
}

static void t_the_last_stored_start_wins_even_when_it_is_lower(ctest_t *test) {
    CHECK(test, call_bench_open(NUMBER, SYSTEM, SCOPE));
    CHECK_EQ_I64(test, call_bench_fold_started(8), EVTEST_OK);
    CHECK_EQ_I64(test, call_bench_fold_started(3), EVTEST_OK);
    CHECK(test, answers_only_for(3, 8));
    CHECK(test, answers_only_for(3, 3));
}

static void t_a_refold_restores_the_start_from_the_journal(ctest_t *test) {
    CHECK(test, call_bench_open(NUMBER, SYSTEM, SCOPE));
    CHECK_EQ_I64(test, call_bench_fold_started(11), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_refold(call_bench_kit()), EVTEST_OK);
    CHECK_EQ_U64(test, call_bench_starts(), 11);
    CHECK(test, answers_only_for(11, 11));
}

static void t_a_dropped_old_envelope_changes_no_state(ctest_t *test) {
    CHECK(test, call_bench_open(NUMBER, SYSTEM, SCOPE));
    CHECK_EQ_I64(test, call_bench_fold_started(6), EVTEST_OK);
    CHECK_EQ_I64(test, send_with_starts(5), EVTEST_OK);
    CHECK_EQ_U64(test, call_bench_starts(), 6);
    CHECK(test, call_bench_silent());
}

static void t_the_start_does_not_depend_on_the_systems_number(ctest_t *test) {
    for (uint16_t system = 1; system <= CALL_SYSTEM_MAX; system++) {
        call_request request = call_bench_envelope(system, 1, 12);
        CHECK(test, call_bench_open(1, system, 1));
        CHECK_EQ_I64(test, call_bench_fold_started(12), EVTEST_OK);
        CHECK_EQ_I64(test, call_bench_send_stored(&request, NULL, 0), EVTEST_OK);
        CHECK(test, call_bench_is_asked(&request, NULL, 0));
    }
}

CTEST_SUITE("call_starts",
            {"an_envelope_of_the_current_start_is_unwrapped", t_an_envelope_of_the_current_start_is_unwrapped},
            {"an_envelope_of_an_older_start_is_dropped", t_an_envelope_of_an_older_start_is_dropped},
            {"an_envelope_of_a_newer_start_is_dropped", t_an_envelope_of_a_newer_start_is_dropped},
            {"a_restart_takes_the_new_starts_and_drops_the_old_envelope",
             t_a_restart_takes_the_new_starts_and_drops_the_old_envelope},
            {"a_restart_emits_nothing_and_waits_for_nothing", t_a_restart_emits_nothing_and_waits_for_nothing},
            {"before_any_start_only_the_zero_start_is_unwrapped", t_before_any_start_only_the_zero_start_is_unwrapped},
            {"the_extreme_stored_starts_are_taken_as_given", t_the_extreme_stored_starts_are_taken_as_given},
            {"the_last_stored_start_wins_even_when_it_is_lower", t_the_last_stored_start_wins_even_when_it_is_lower},
            {"a_refold_restores_the_start_from_the_journal", t_a_refold_restores_the_start_from_the_journal},
            {"a_dropped_old_envelope_changes_no_state", t_a_dropped_old_envelope_changes_no_state},
            {"the_start_does_not_depend_on_the_systems_number", t_the_start_does_not_depend_on_the_systems_number})
