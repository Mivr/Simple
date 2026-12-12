#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/hostsim/tests/storm.h"

enum { HALF_SECOND_MS = 500, SECOND_MS = 1000, MINUTE = 60, BURST = HOSTSIM_CLIENTS };

enum { SPACED_CALLS = 15, SPACED_EVERY = 30, SPACED_RUN = 480, SPACED_STARTS = 6, SPACED_MARKED_GAP = 90 };

static const char FORGED[] = "second_key_own_kid";

static bool keys_served(void) {
    return fix_init() && hostsim_serve_keys(&fix_sim) == 1 && storm_serving() &&
           hostsim_quiesce(&fix_sim) == HOSTSIM_RUNNING;
}

static uint32_t answered_with(const char *text) {
    uint32_t found = 0;
    for (uint32_t client = 1; client <= fix_sim.client_count; client++) found += fix_answer_has(client, text) ? 1u : 0u;
    return found;
}

static void t_a_burst_of_unknown_keys_starts_one_fetch(ctest_t *test) {
    CHECK(test, keys_served());
    CHECK(test, storm_turn_to_age(MINUTE));
    for (uint32_t index = 0; index < BURST; index++) CHECK(test, fix_call(hostsim_now(&fix_sim), FORGED) != 0);
    CHECK_EQ_I64(test, hostsim_quiesce(&fix_sim), HOSTSIM_RUNNING);
    storm_note();
    CHECK_EQ_U64(test, answered_with("present 1 verdict 07 email "), BURST);
    CHECK_EQ_U64(test, storm_log.count, 2);
    CHECK_EQ_U64(test, fix_pace()->last_call, 2);
    CHECK_EQ_U64(test, fix_pace()->reason, SIGNIN_UNKNOWN_KEY);
    CHECK_EQ_U64(test, hostsim_rule_used(&fix_sim, 1), 2);
    CHECK_EQ_U64(test, fix_book_of()->signed_in, 0);
}

static void t_forged_keys_fetch_at_most_once_a_minute(ctest_t *test) {
    storm_calls calls = {.token = FORGED, .first_s = SPACED_EVERY - 1u, .every_s = SPACED_EVERY, .count = SPACED_CALLS};
    CHECK(test, keys_served());
    CHECK(test, storm_run(SPACED_RUN, &calls));
    CHECK_EQ_U64(test, answered_with("present 1 verdict 07 email "), SPACED_CALLS);
    CHECK_EQ_U64(test, storm_log.count, SPACED_STARTS);
    CHECK_EQ_U64(test, storm_gap(1), MINUTE);
    for (uint32_t index = 2; index < SPACED_STARTS; index++) CHECK_EQ_U64(test, storm_gap(index), SPACED_MARKED_GAP);
    CHECK_EQ_U64(test, hostsim_rule_used(&fix_sim, 1), SPACED_STARTS);
    CHECK_EQ_U64(test, fix_pace()->fetches, SPACED_STARTS);
    CHECK_EQ_U64(test, fix_pace()->reason, SIGNIN_UNKNOWN_KEY);
    CHECK_EQ_U64(test, fix_pace()->failures, 0);
}

static void settle(uint32_t client) {
    while (!hostsim_settled(&fix_sim, client) && hostsim_turn(&fix_sim) == HOSTSIM_RUNNING) storm_note();
}

static void t_an_unknown_key_waits_59_s_and_fetches_at_60_s(ctest_t *test) {
    uint32_t early;
    uint32_t due;
    CHECK(test, keys_served());
    CHECK(test, storm_turn_to_age(MINUTE - 2u));
    early = fix_call(hostsim_now(&fix_sim) + HALF_SECOND_MS, FORGED);
    due = fix_call(hostsim_now(&fix_sim) + HALF_SECOND_MS + SECOND_MS, FORGED);
    settle(early);
    CHECK(test, fix_answer_has(early, "present 1 verdict 07"));
    CHECK_EQ_U64(test, fix_pace()->start_age_s, MINUTE - 1u);
    CHECK_EQ_U64(test, fix_pace()->last_call, 1);
    settle(due);
    CHECK(test, fix_answer_has(due, "present 1 verdict 07"));
    CHECK_EQ_U64(test, fix_pace()->last_call, 2);
    CHECK_EQ_U64(test, fix_pace()->reason, SIGNIN_UNKNOWN_KEY);
    CHECK_EQ_U64(test, storm_gap(1), MINUTE);
    CHECK_EQ_I64(test, hostsim_quiesce(&fix_sim), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, hostsim_rule_used(&fix_sim, 1), 2);
    CHECK_EQ_U64(test, fix_keys()->store.n_keys, 1);
}

static void t_a_start_is_never_paced(ctest_t *test) {
    CHECK(test, fix_init());
    CHECK_EQ_U64(test, storm_failing(STORM_UNAVAILABLE, 0, 1), 1);
    CHECK_EQ_U64(test, hostsim_serve_keys(&fix_sim), 2);
    CHECK(test, storm_serving());
    CHECK_EQ_I64(test, hostsim_quiesce(&fix_sim), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, fix_pace()->failures, 1);
    CHECK(test, fix_pace()->start_age_s < MINUTE);
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
    CHECK_EQ_I64(test, fix_start(), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, fix_pace()->last_call, 2);
    CHECK_EQ_U64(test, fix_pace()->reason, SIGNIN_START);
    CHECK_EQ_I64(test, hostsim_quiesce(&fix_sim), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, hostsim_rule_used(&fix_sim, 2), 1);
    CHECK_EQ_U64(test, fix_pace()->failures, 0);
    CHECK_EQ_U64(test, fix_keys()->store.n_keys, 1);
}

CTEST_SUITE("hostsim_storm", {"a_burst_of_unknown_keys_starts_one_fetch", t_a_burst_of_unknown_keys_starts_one_fetch},
            {"forged_keys_fetch_at_most_once_a_minute", t_forged_keys_fetch_at_most_once_a_minute},
            {"an_unknown_key_waits_59_s_and_fetches_at_60_s", t_an_unknown_key_waits_59_s_and_fetches_at_60_s},
            {"a_start_is_never_paced", t_a_start_is_never_paced})
