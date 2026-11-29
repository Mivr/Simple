#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/access/keysync/keysync.h"
#include "systems/club/access/keysync/tests/ksfx.h"
#include "systems/club/access/keywire/keywire.h"

enum { HOUR = 3600, SIX_HOURS = 6 * HOUR, STARTS_CAP = 32, N_OUTCOMES = CLUB_NET_NOT_CONFIGURED + 1 };

static int64_t g_starts[STARTS_CAP];

static keysync_slice_t slice_now(void) {
    keysync_slice_t s;
    memcpy(&s, ksfx_slice(), sizeof s);
    return s;
}

static void t_hub_opens_and_a_tick_fans_out_to_two_signals(ctest_t *t) {
    CHECK_EQ_I64(t, ksfx_open(), HUB_OK);
    CHECK_EQ_I64(t, ksfx_tick_at(KSFX_T0), HUB_OK);
    CHECK_EQ_U64(t, ksfx_n_signals(), 2);
    CHECK_EQ_U64(t, ksfx_signal(0)->h.type, KEYSYNC_STARTED);
    CHECK_EQ_U64(t, ksfx_signal(1)->h.type, CLUB_NET_WANTED);
    CHECK_EQ_U64(t, ksfx_facts_seen(), 0);
}

static void t_first_tick_ever_starts_a_scheduled_fetch(ctest_t *t) {
    keysync_started_t started;
    club_net_wanted_t wanted;
    keywire_fetch_arg_t arg;
    CHECK_EQ_I64(t, ksfx_open(), HUB_OK);
    CHECK_EQ_I64(t, ksfx_tick_at(KSFX_T0), HUB_OK);
    CHECK(t, ksfx_started(&started));
    CHECK(t, ksfx_net_wanted(&wanted));
    memcpy(&arg, wanted.arg, sizeof arg);
    CHECK_EQ_U64(t, started.reason, KEYSYNC_REASON_SCHEDULE);
    CHECK_EQ_U64(t, started.call, 1);
    CHECK_EQ_U64(t, wanted.call, 1);
    CHECK_EQ_U64(t, wanted.adapter, CLUB_ADAPTER_ACCESS);
    CHECK_EQ_U64(t, wanted.op, KEYWIRE_OP_FETCH);
    CHECK_EQ_U64(t, wanted.deadline_ms, KEYSYNC_DEADLINE_MS);
    CHECK_EQ_I64(t, arg.started_utc, KSFX_T0);
    CHECK_EQ_U64(t, ksfx_slice()->in_flight, 1);
}

static void t_ticks_over_six_hours_fetch_once_an_hour(ctest_t *t) {
    ksfx_plan_t plan = {KSFX_T0, KSFX_T0 + SIX_HOURS, CLUB_NET_OK, 0, 0};
    CHECK_EQ_I64(t, ksfx_open(), HUB_OK);
    CHECK_EQ_U64(t, ksfx_simulate(&plan, g_starts, STARTS_CAP), 7);
    for (size_t k = 0; k < 7; k++) {
        CHECK_EQ_I64(t, g_starts[k], KSFX_T0 + (int64_t)k * HOUR);
    }
    CHECK_EQ_U64(t, ksfx_slice()->fetches, 7);
    CHECK_EQ_U64(t, ksfx_slice()->reason, KEYSYNC_REASON_SCHEDULE);
    CHECK_EQ_U64(t, ksfx_facts_seen(), 0);
    CHECK_EQ_U64(t, ksfx_signals_lost(), 0);
}

static void t_tick_at_3599_s_waits_and_at_3600_s_fetches(ctest_t *t) {
    CHECK_EQ_I64(t, ksfx_open(), HUB_OK);
    CHECK_EQ_I64(t, ksfx_tick_at(KSFX_T0), HUB_OK);
    CHECK_EQ_I64(t, ksfx_answer(CLUB_NET_OK, 200, 0, KSFX_T0 + 1), HUB_OK);
    CHECK_EQ_I64(t, ksfx_tick_at(KSFX_T0 + 1 + 3599), HUB_OK);
    CHECK_EQ_U64(t, ksfx_n_signals(), 0);
    CHECK_EQ_I64(t, ksfx_tick_at(KSFX_T0 + 1 + 3600), HUB_OK);
    CHECK_EQ_U64(t, ksfx_count(KEYSYNC_STARTED), 1);
}

static void check_outcome(ctest_t *t, uint8_t outcome) {
    keysync_ended_t ended;
    club_sync_status_t status;
    CHECK_EQ_I64(t, ksfx_open(), HUB_OK);
    CHECK_EQ_I64(t, ksfx_tick_at(KSFX_T0), HUB_OK);
    CHECK_EQ_I64(t, ksfx_answer(outcome, outcome == CLUB_NET_OK ? 200 : 401, 0, KSFX_T0 + 2), HUB_OK);
    CHECK_EQ_U64(t, ksfx_n_signals(), 1);
    CHECK(t, ksfx_ended(&ended));
    CHECK_EQ_U64(t, ended.outcome, outcome);
    CHECK(t, keysync_status(ksfx_slice(), &status));
    CHECK_EQ_U64(t, status.in_flight, 0);
    CHECK_EQ_U64(t, ksfx_slice()->fetches, 1);
    CHECK_EQ_U64(t, ksfx_slice()->failures, outcome == CLUB_NET_OK ? 0 : 1);
    CHECK_EQ_I64(t, status.last_ok_utc, outcome == CLUB_NET_OK ? KSFX_T0 + 2 : 0);
    CHECK_EQ_I64(t, status.last_failure_utc, outcome == CLUB_NET_OK ? 0 : KSFX_T0 + 2);
    CHECK_EQ_U64(t, status.last_outcome, outcome);
    CHECK_EQ_U64(t, ksfx_slice()->n_keys, outcome == CLUB_NET_OK ? 2 : 0);
}

static void t_each_net_outcome_ends_the_call(ctest_t *t) {
    for (uint8_t outcome = 0; outcome < N_OUTCOMES; outcome++) {
        check_outcome(t, outcome);
    }
}

static void t_sync_now_asks_once_and_the_next_tick_starts_a_manual_fetch(ctest_t *t) {
    ev_t now = ksfx_sync_now(CLUB_ADAPTER_ACCESS);
    keysync_started_t started;
    CHECK_EQ_I64(t, ksfx_open(), HUB_OK);
    CHECK_EQ_I64(t, ksfx_tick_at(KSFX_T0), HUB_OK);
    CHECK_EQ_I64(t, ksfx_answer(CLUB_NET_OK, 200, 0, KSFX_T0), HUB_OK);
    CHECK_EQ_I64(t, ksfx_run(&now), HUB_OK);
    CHECK_EQ_U64(t, ksfx_count(KEYSYNC_ASKED), 1);
    CHECK_EQ_U64(t, ksfx_slice()->asked, 1);
    CHECK_EQ_I64(t, ksfx_run(&now), HUB_OK);
    CHECK_EQ_U64(t, ksfx_n_signals(), 0);
    CHECK_EQ_I64(t, ksfx_tick_at(KSFX_T0 + 5), HUB_OK);
    CHECK(t, ksfx_started(&started));
    CHECK_EQ_U64(t, started.reason, KEYSYNC_REASON_MANUAL);
    CHECK_EQ_U64(t, ksfx_slice()->asked, 0);
    CHECK_EQ_I64(t, ksfx_run(&now), HUB_OK);
    CHECK_EQ_U64(t, ksfx_n_signals(), 0);
}

static void t_sync_now_for_another_adapter_does_nothing(ctest_t *t) {
    ev_t icash = ksfx_sync_now(CLUB_ADAPTER_ICASH);
    ev_t d1 = ksfx_sync_now(CLUB_ADAPTER_D1);
    CHECK_EQ_I64(t, ksfx_open(), HUB_OK);
    CHECK_EQ_I64(t, ksfx_run(&icash), HUB_OK);
    CHECK_EQ_I64(t, ksfx_run(&d1), HUB_OK);
    CHECK_EQ_U64(t, ksfx_n_signals(), 0);
    CHECK_EQ_U64(t, ksfx_slice()->asked, 0);
}

static void t_start_while_busy_and_done_for_another_call_do_nothing(ctest_t *t) {
    ev_t other = ksfx_done(2, CLUB_NET_OK, 200, 0, KSFX_T0 + 1);
    keysync_slice_t before;
    CHECK_EQ_I64(t, ksfx_open(), HUB_OK);
    CHECK_EQ_I64(t, ksfx_tick_at(KSFX_T0), HUB_OK);
    before = slice_now();
    CHECK_EQ_I64(t, ksfx_want_at(KSFX_T0 + 1, KEYSYNC_REASON_START), HUB_OK);
    CHECK_EQ_U64(t, ksfx_n_signals(), 0);
    CHECK_EQ_I64(t, ksfx_run(&other), HUB_OK);
    CHECK_EQ_U64(t, ksfx_n_signals(), 0);
    CHECK_EQ_MEM(t, ksfx_slice(), sizeof before, &before, sizeof before);
}

static void t_repeated_inputs_add_nothing(ctest_t *t) {
    ev_t done = ksfx_done(1, CLUB_NET_OK, 200, 0, KSFX_T0 + 1);
    ev_t now = ksfx_sync_now(CLUB_ADAPTER_ACCESS);
    keysync_slice_t before;
    CHECK_EQ_I64(t, ksfx_open(), HUB_OK);
    CHECK_EQ_I64(t, ksfx_tick_at(KSFX_T0), HUB_OK);
    CHECK_EQ_I64(t, ksfx_run(&done), HUB_OK);
    CHECK_EQ_U64(t, ksfx_count(KEYSYNC_ENDED), 1);
    before = slice_now();
    for (int k = 0; k < 3; k++) {
        CHECK_EQ_I64(t, ksfx_run(&done), HUB_OK);
        CHECK_EQ_U64(t, ksfx_n_signals(), 0);
        CHECK_EQ_I64(t, ksfx_tick_at(KSFX_T0 + 2), HUB_OK);
        CHECK_EQ_U64(t, ksfx_n_signals(), 0);
    }
    CHECK_EQ_MEM(t, ksfx_slice(), sizeof before, &before, sizeof before);
    CHECK_EQ_I64(t, ksfx_run(&now), HUB_OK);
    before = slice_now();
    CHECK_EQ_I64(t, ksfx_run(&now), HUB_OK);
    CHECK_EQ_MEM(t, ksfx_slice(), sizeof before, &before, sizeof before);
}

static void t_no_event_of_access_reaches_the_fact_callback(ctest_t *t) {
    ksfx_plan_t plan = {KSFX_T0, KSFX_T0 + 2 * HOUR, CLUB_NET_UNREACHABLE, 0, 3};
    ev_t now = ksfx_sync_now(CLUB_ADAPTER_ACCESS);
    CHECK_EQ_I64(t, ksfx_open(), HUB_OK);
    CHECK(t, ksfx_simulate(&plan, g_starts, STARTS_CAP) > 0);
    CHECK_EQ_I64(t, ksfx_run(&now), HUB_OK);
    CHECK_EQ_I64(t, ksfx_tick_at(KSFX_T0 + 3 * HOUR), HUB_OK);
    CHECK_EQ_I64(t, ksfx_answer(CLUB_NET_OK, 200, 0, KSFX_T0 + 3 * HOUR), HUB_OK);
    CHECK_EQ_U64(t, ksfx_facts_seen(), 0);
    CHECK_EQ_U64(t, ksfx_signals_lost(), 0);
}

static void t_restart_from_a_zeroed_slice_fetches_at_once(ctest_t *t) {
    keysync_slice_t zero;
    keysync_started_t started;
    ksfx_plan_t plan = {KSFX_T0, KSFX_T0 + HOUR, CLUB_NET_OK, 0, 1};
    memset(&zero, 0, sizeof zero);
    CHECK_EQ_I64(t, ksfx_open(), HUB_OK);
    CHECK(t, ksfx_simulate(&plan, g_starts, STARTS_CAP) > 0);
    CHECK_EQ_I64(t, ksfx_open(), HUB_OK);
    CHECK_EQ_I64(t, ksfx_replay_log(), HUB_OK);
    CHECK_EQ_MEM(t, ksfx_slice(), sizeof zero, &zero, sizeof zero);
    CHECK_EQ_I64(t, ksfx_tick_at(KSFX_T0 + HOUR + 1), HUB_OK);
    CHECK(t, ksfx_started(&started));
    CHECK_EQ_U64(t, started.call, 1);
    CHECK_EQ_U64(t, started.reason, KEYSYNC_REASON_SCHEDULE);
}

static void t_clock_moved_back_starts_a_fetch(ctest_t *t) {
    CHECK_EQ_I64(t, ksfx_open(), HUB_OK);
    CHECK_EQ_I64(t, ksfx_tick_at(KSFX_T0), HUB_OK);
    CHECK_EQ_I64(t, ksfx_answer(CLUB_NET_OK, 200, 0, KSFX_T0), HUB_OK);
    CHECK_EQ_I64(t, ksfx_tick_at(KSFX_T0 + 10), HUB_OK);
    CHECK_EQ_U64(t, ksfx_n_signals(), 0);
    CHECK_EQ_I64(t, ksfx_tick_at(KSFX_T0 - 100), HUB_OK);
    CHECK_EQ_U64(t, ksfx_count(KEYSYNC_STARTED), 1);
}

CTEST_SUITE("keysync_hub",
            {"hub_opens_and_a_tick_fans_out_to_two_signals", t_hub_opens_and_a_tick_fans_out_to_two_signals},
            {"first_tick_ever_starts_a_scheduled_fetch", t_first_tick_ever_starts_a_scheduled_fetch},
            {"ticks_over_six_hours_fetch_once_an_hour", t_ticks_over_six_hours_fetch_once_an_hour},
            {"tick_at_3599_s_waits_and_at_3600_s_fetches", t_tick_at_3599_s_waits_and_at_3600_s_fetches},
            {"each_net_outcome_ends_the_call", t_each_net_outcome_ends_the_call},
            {"sync_now_asks_once_and_the_next_tick_starts_a_manual_fetch",
             t_sync_now_asks_once_and_the_next_tick_starts_a_manual_fetch},
            {"sync_now_for_another_adapter_does_nothing", t_sync_now_for_another_adapter_does_nothing},
            {"start_while_busy_and_done_for_another_call_do_nothing",
             t_start_while_busy_and_done_for_another_call_do_nothing},
            {"repeated_inputs_add_nothing", t_repeated_inputs_add_nothing},
            {"no_event_of_access_reaches_the_fact_callback", t_no_event_of_access_reaches_the_fact_callback},
            {"restart_from_a_zeroed_slice_fetches_at_once", t_restart_from_a_zeroed_slice_fetches_at_once},
            {"clock_moved_back_starts_a_fetch", t_clock_moved_back_starts_a_fetch})
