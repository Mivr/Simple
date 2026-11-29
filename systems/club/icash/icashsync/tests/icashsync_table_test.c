#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/icash/icashsync/tests/syncfx.h"

enum {
    STATE_IDLE_QUIET,
    STATE_IDLE_DUE,
    STATE_IN_FLIGHT,
    STATE_IN_FLIGHT_A_MINUTE,
    STATE_BACKING_OFF,
    STATE_NOT_CONFIGURED,
    STATE_REQUESTED_IN_FLIGHT,
    STATES
};

enum {
    INPUT_TICK_WITHOUT_TIME,
    INPUT_TICK,
    INPUT_SYNC_NOW,
    INPUT_SYNC_NOW_OTHER,
    INPUT_DONE,
    INPUT_DONE_OTHER_CALL,
    INPUT_DONE_OTHER_ADAPTER,
    INPUT_LISTED_COMPLETED,
    INPUT_LISTED_OPEN_UNSORTED,
    INPUT_LISTED_BAD,
    INPUTS
};

enum { E_NONE = 0, E_STARTED = 1, E_ENDED = 2, E_REQUESTED = 3, E_QUEUED = 4, E_REJECTED = 5 };

static const uint8_t k_expected[STATES][INPUTS] = {
    {E_NONE, E_NONE, E_REQUESTED, E_NONE, E_NONE, E_NONE, E_NONE, E_QUEUED, E_NONE, E_REJECTED},
    {E_NONE, E_STARTED, E_REQUESTED, E_NONE, E_NONE, E_NONE, E_NONE, E_QUEUED, E_NONE, E_REJECTED},
    {E_NONE, E_NONE, E_REQUESTED, E_NONE, E_ENDED, E_NONE, E_NONE, E_QUEUED, E_NONE, E_REJECTED},
    {E_NONE, E_ENDED, E_REQUESTED, E_NONE, E_ENDED, E_NONE, E_NONE, E_QUEUED, E_NONE, E_REJECTED},
    {E_NONE, E_NONE, E_REQUESTED, E_NONE, E_NONE, E_NONE, E_NONE, E_QUEUED, E_NONE, E_REJECTED},
    {E_NONE, E_NONE, E_REQUESTED, E_NONE, E_NONE, E_NONE, E_NONE, E_QUEUED, E_NONE, E_REJECTED},
    {E_NONE, E_NONE, E_NONE, E_NONE, E_ENDED, E_NONE, E_NONE, E_QUEUED, E_NONE, E_REJECTED},
};

static void fly(int64_t started_utc) {
    icash_arg_t arg = sfx_arg(started_utc, 0);
    sfx_in_flight(ICASH_OP_DELETED, &arg);
}

static void want_everything(void) {
    icash_slice_t *s = &sfx_world.sync;
    s->pull_wanted = 1;
    s->pass_wanted = 1;
    s->deleted_wanted = 1;
    s->open_wanted = 1;
}

static void enter(int state) {
    icash_slice_t *s = &sfx_world.sync;
    sfx_reset();
    if (state == STATE_IDLE_QUIET) sfx_quiet(SFX_EVENING);
    if (state == STATE_IN_FLIGHT) fly(SFX_EVENING - 10);
    if (state == STATE_IN_FLIGHT_A_MINUTE) fly(SFX_EVENING - ICASH_GIVE_UP_S);
    if (state == STATE_BACKING_OFF) {
        s->retry_at_utc = SFX_EVENING + 100;
        s->last_outcome = CLUB_NET_TIMEOUT;
    }
    if (state == STATE_NOT_CONFIGURED) {
        s->not_configured = 1;
        s->config_retry_utc = SFX_EVENING + 100;
    }
    if (state == STATE_REQUESTED_IN_FLIGHT) {
        fly(SFX_EVENING - 10);
        want_everything();
    }
}

static ev_t done_for(uint32_t call, uint8_t adapter) {
    ev_t event = sfx_net_done(call, sfx_world.sync.op, CLUB_NET_OK, 200, NULL, SFX_EVENING);
    club_net_done_t net;
    memcpy(&net, event.p.b, sizeof net);
    net.adapter = adapter;
    memcpy(event.p.b, &net, sizeof net);
    return event;
}

static ev_t listing(int input) {
    const uint32_t ids[] = {4242};
    if (input == INPUT_LISTED_COMPLETED) return sfx_listed(ICASH_PASS_COMPLETED, ids, 1, 0, 0);
    if (input == INPUT_LISTED_OPEN_UNSORTED) return sfx_listed(ICASH_PASS_OPEN, ids, 1, 0, ICASH_LISTED_UNSORTED);
    return sfx_listed(ICASH_PASS_OPEN + 1, ids, 1, 0, 0);
}

static ev_t input_of(int input) {
    uint32_t call = sfx_world.sync.call;
    if (input == INPUT_TICK_WITHOUT_TIME) return sfx_tick(0);
    if (input == INPUT_TICK) return sfx_tick(SFX_EVENING);
    if (input == INPUT_SYNC_NOW) return sfx_sync_now(CLUB_ADAPTER_ICASH);
    if (input == INPUT_SYNC_NOW_OTHER) return sfx_sync_now(CLUB_ADAPTER_ACCESS);
    if (input == INPUT_DONE) return done_for(call, CLUB_ADAPTER_ICASH);
    if (input == INPUT_DONE_OTHER_CALL) return done_for(call + 1u, CLUB_ADAPTER_ICASH);
    if (input == INPUT_DONE_OTHER_ADAPTER) return done_for(call, CLUB_ADAPTER_D1);
    return listing(input);
}

static bool emitted_as_expected(uint8_t expected) {
    static const uint16_t started[] = {ICASH_STARTED, CLUB_NET_WANTED};
    static const uint16_t ended[] = {ICASH_ENDED};
    static const uint16_t requested[] = {ICASH_SYNC_REQUESTED};
    static const uint16_t queued[] = {ICASH_QUEUED};
    static const uint16_t rejected[] = {ICASH_REJECTED};
    if (expected == E_STARTED) return sfx_emitted_types(started, 2);
    if (expected == E_ENDED) return sfx_emitted_types(ended, 1);
    if (expected == E_REQUESTED) return sfx_emitted_types(requested, 1);
    if (expected == E_QUEUED) return sfx_emitted_types(queued, 1);
    if (expected == E_REJECTED) return sfx_emitted_types(rejected, 1);
    return sfx_out.n == 0;
}

static bool cell_holds(int state, int input) {
    ev_t event;
    enter(state);
    event = input_of(input);
    (void)sfx_react(&event);
    return emitted_as_expected(k_expected[state][input]);
}

static void check_row(ctest_t *t, int state) {
    int input;
    for (input = 0; input < INPUTS; input++) CHECK_EQ_I64(t, cell_holds(state, input) ? -1 : input, -1);
}

static void t_idle_with_nothing_due(ctest_t *t) {
    check_row(t, STATE_IDLE_QUIET);
}

static void t_idle_with_everything_due(ctest_t *t) {
    check_row(t, STATE_IDLE_DUE);
}

static void t_a_call_in_flight(ctest_t *t) {
    check_row(t, STATE_IN_FLIGHT);
}

static void t_a_call_in_flight_for_a_minute(ctest_t *t) {
    check_row(t, STATE_IN_FLIGHT_A_MINUTE);
}

static void t_backing_off_after_a_failure(ctest_t *t) {
    check_row(t, STATE_BACKING_OFF);
}

static void t_waiting_for_configuration(ctest_t *t) {
    check_row(t, STATE_NOT_CONFIGURED);
}

static void t_a_sync_already_requested_with_a_call_in_flight(ctest_t *t) {
    check_row(t, STATE_REQUESTED_IN_FLIGHT);
}

static void t_no_cell_emits_more_than_three(ctest_t *t) {
    int state, input;
    for (state = 0; state < STATES; state++) {
        for (input = 0; input < INPUTS; input++) {
            ev_t event;
            enter(state);
            event = input_of(input);
            CHECK(t, sfx_react(&event) <= ICASH_MAX_EMIT);
        }
    }
}

CTEST_SUITE("icashsync_table",
            {"idle_with_nothing_due", t_idle_with_nothing_due},
            {"idle_with_everything_due", t_idle_with_everything_due},
            {"a_call_in_flight", t_a_call_in_flight},
            {"a_call_in_flight_for_a_minute", t_a_call_in_flight_for_a_minute},
            {"backing_off_after_a_failure", t_backing_off_after_a_failure},
            {"waiting_for_configuration", t_waiting_for_configuration},
            {"a_sync_already_requested_with_a_call_in_flight", t_a_sync_already_requested_with_a_call_in_flight},
            {"no_cell_emits_more_than_three", t_no_cell_emits_more_than_three})
