#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/d1/d1sync/tests/d1fx.h"

enum { NOW = DFX_NOW, FAR = DFX_NOW + 100000 };

enum {
    STATE_NOT_CONFIGURED,
    STATE_IDLE_SOMETHING_DUE,
    STATE_IDLE_NOTHING_DUE,
    STATE_BACKING_OFF,
    STATE_BUCKET_EMPTY,
    STATE_IN_FLIGHT,
    STATE_IN_FLIGHT_TWO_MINUTES,
    STATE_RESTARTED,
    STATES
};

enum {
    INPUT_TICK,
    INPUT_TICK_COUNTS_DIFFER,
    INPUT_SYNC_NOW,
    INPUT_SYNC_NOW_OTHER,
    INPUT_DONE_OF_THE_CALL,
    INPUT_DONE_OF_ANOTHER_CALL,
    INPUT_DONE_OF_ANOTHER_ADAPTER,
    INPUTS
};

enum { E_NONE, E_COUNTS, E_WAKE, E_CALL, E_COUNTS_CALL, E_ENDED };

static const uint8_t k_expected[STATES][INPUTS] = {
    {E_NONE, E_COUNTS, E_WAKE, E_NONE, E_NONE, E_NONE, E_NONE},
    {E_CALL, E_COUNTS_CALL, E_WAKE, E_NONE, E_NONE, E_NONE, E_NONE},
    {E_NONE, E_COUNTS, E_WAKE, E_NONE, E_NONE, E_NONE, E_NONE},
    {E_NONE, E_COUNTS, E_WAKE, E_NONE, E_NONE, E_NONE, E_NONE},
    {E_NONE, E_COUNTS, E_WAKE, E_NONE, E_NONE, E_NONE, E_NONE},
    {E_NONE, E_COUNTS, E_WAKE, E_NONE, E_ENDED, E_NONE, E_NONE},
    {E_CALL, E_COUNTS_CALL, E_WAKE, E_NONE, E_ENDED, E_NONE, E_NONE},
    {E_CALL, E_COUNTS_CALL, E_WAKE, E_NONE, E_NONE, E_NONE, E_NONE},
};

static void quiet(void) {
    uint8_t stream;
    memset(&dfx_state, 0, sizeof dfx_state);
    for (stream = 0; stream < D1_STREAMS; stream++) dfx_state.run.stream[stream].due_utc = FAR;
    dfx_state.run.configured = 1;
    dfx_state.run.now_utc = NOW - 1;
}

static void fly(int64_t started_utc) {
    d1_arg_changed_t arg = dfx_changed_arg(1000, 0);
    quiet();
    dfx_start(D1_OP_RESV_CHANGED, &arg, started_utc);
}

static void enter(int state) {
    quiet();
    if (state == STATE_NOT_CONFIGURED || state == STATE_IDLE_SOMETHING_DUE || state == STATE_BACKING_OFF ||
        state == STATE_BUCKET_EMPTY) {
        dfx_state.run.stream[D1_STREAM_SERIES].due_utc = NOW - 1;
    }
    if (state == STATE_NOT_CONFIGURED) dfx_state.run.not_configured = 1;
    if (state == STATE_BACKING_OFF) dfx_state.run.backoff_utc = NOW + 30;
    if (state == STATE_BUCKET_EMPTY) dfx_state.run.tat_utc = NOW + 120;
    if (state == STATE_IN_FLIGHT) fly(NOW - 10);
    if (state == STATE_IN_FLIGHT_TWO_MINUTES) fly(NOW - D1_STALE_S);
    if (state == STATE_RESTARTED) memset(&dfx_state, 0, sizeof dfx_state);
}

static ev_t done_of(uint32_t call, uint8_t adapter) {
    d1_done_changed_t answer = dfx_changed_done(0, 0, 0);
    ev_t event = dfx_ev_done(call, dfx_state.run.op, CLUB_NET_OK, 200, &answer);
    event.p.b[6] = adapter;
    dfx_set_done_time(&event, NOW, 0);
    return event;
}

static ev_t input_of(int input) {
    if (input == INPUT_TICK_COUNTS_DIFFER) dfx_state.counts.waiting = 7;
    if (input == INPUT_SYNC_NOW) return dfx_ev_sync_now(CLUB_ADAPTER_D1);
    if (input == INPUT_SYNC_NOW_OTHER) return dfx_ev_sync_now(CLUB_ADAPTER_ACCESS);
    if (input == INPUT_DONE_OF_THE_CALL) return done_of(dfx_state.run.call, CLUB_ADAPTER_D1);
    if (input == INPUT_DONE_OF_ANOTHER_CALL) return done_of(dfx_state.run.call + 1u, CLUB_ADAPTER_D1);
    if (input == INPUT_DONE_OF_ANOTHER_ADAPTER) return done_of(dfx_state.run.call, CLUB_ADAPTER_ICASH);
    return dfx_ev_tick(NOW);
}

static bool emitted(uint8_t expected) {
    static const uint16_t counts[] = {D1_COUNTS};
    static const uint16_t wake[] = {D1_WAKE};
    static const uint16_t call[] = {D1_STARTED, CLUB_NET_WANTED};
    static const uint16_t counts_call[] = {D1_COUNTS, D1_STARTED, CLUB_NET_WANTED};
    static const uint16_t ended[] = {D1_ENDED};
    if (expected == E_COUNTS) return dfx_out_types(counts, 1);
    if (expected == E_WAKE) return dfx_out_types(wake, 1);
    if (expected == E_CALL) return dfx_out_types(call, 2);
    if (expected == E_COUNTS_CALL) return dfx_out_types(counts_call, 3);
    if (expected == E_ENDED) return dfx_out_types(ended, 1);
    return dfx_out.total == 0;
}

static void check_row(ctest_t *t, int state) {
    int input;
    for (input = 0; input < INPUTS; input++) {
        ev_t event;
        enter(state);
        event = input_of(input);
        (void)dfx_react(&event);
        CHECK(t, emitted(k_expected[state][input]));
    }
}

static void t_not_configured(ctest_t *t) {
    CHECK(t, dfx_open());
    check_row(t, STATE_NOT_CONFIGURED);
}

static void t_idle_with_something_due(ctest_t *t) {
    CHECK(t, dfx_open());
    check_row(t, STATE_IDLE_SOMETHING_DUE);
}

static void t_idle_with_nothing_due(ctest_t *t) {
    CHECK(t, dfx_open());
    check_row(t, STATE_IDLE_NOTHING_DUE);
}

static void t_backing_off(ctest_t *t) {
    CHECK(t, dfx_open());
    check_row(t, STATE_BACKING_OFF);
}

static void t_bucket_empty(ctest_t *t) {
    CHECK(t, dfx_open());
    check_row(t, STATE_BUCKET_EMPTY);
}

static void t_in_flight(ctest_t *t) {
    CHECK(t, dfx_open());
    check_row(t, STATE_IN_FLIGHT);
}

static void t_in_flight_for_two_minutes(ctest_t *t) {
    CHECK(t, dfx_open());
    check_row(t, STATE_IN_FLIGHT_TWO_MINUTES);
}

static void t_restarted_with_a_zero_slice(ctest_t *t) {
    CHECK(t, dfx_open());
    check_row(t, STATE_RESTARTED);
}

static void t_sync_now_when_not_configured_lets_the_next_tick_try_once(ctest_t *t) {
    ev_t sync_now = dfx_ev_sync_now(CLUB_ADAPTER_D1), tick = dfx_ev_tick(NOW + 1);
    CHECK(t, dfx_open());
    enter(STATE_NOT_CONFIGURED);
    (void)dfx_step(&sync_now);
    CHECK_EQ_U64(t, dfx_state.run.not_configured, 0);
    CHECK_EQ_U64(t, dfx_step(&tick), 2);
    CHECK_EQ_U64(t, dfx_state.run.op, D1_OP_RESV_CHANGED);
}

static void t_a_late_answer_of_a_lost_call_is_ignored(ctest_t *t) {
    ev_t tick = dfx_ev_tick(NOW), late;
    CHECK(t, dfx_open());
    enter(STATE_IN_FLIGHT_TWO_MINUTES);
    late = done_of(dfx_state.run.call, CLUB_ADAPTER_D1);
    CHECK_EQ_U64(t, dfx_step(&tick), 2);
    CHECK_EQ_U64(t, dfx_state.run.call, 2);
    CHECK_EQ_U64(t, dfx_react(&late), 0);
}

static void t_no_cell_emits_more_than_three(ctest_t *t) {
    int state, input;
    CHECK(t, dfx_open());
    for (state = 0; state < STATES; state++) {
        for (input = 0; input < INPUTS; input++) {
            ev_t event;
            enter(state);
            event = input_of(input);
            CHECK(t, dfx_react(&event) <= 3);
        }
    }
}

CTEST_SUITE("d1sync_table", {"not_configured", t_not_configured},
            {"idle_with_something_due", t_idle_with_something_due}, {"idle_with_nothing_due", t_idle_with_nothing_due},
            {"backing_off", t_backing_off}, {"bucket_empty", t_bucket_empty}, {"in_flight", t_in_flight},
            {"in_flight_for_two_minutes", t_in_flight_for_two_minutes},
            {"restarted_with_a_zero_slice", t_restarted_with_a_zero_slice},
            {"sync_now_when_not_configured_lets_the_next_tick_try_once",
             t_sync_now_when_not_configured_lets_the_next_tick_try_once},
            {"a_late_answer_of_a_lost_call_is_ignored", t_a_late_answer_of_a_lost_call_is_ignored},
            {"no_cell_emits_more_than_three", t_no_cell_emits_more_than_three})
