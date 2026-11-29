#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/access/keysync/keysync.h"
#include "systems/club/access/keysync/tests/ksfx.h"
#include "systems/club/access/keywire/keywire.h"

typedef enum { FRESH, KEYS_NEW, KEYS_MINUTE_OLD, ASKED, BUSY, BACKING_OFF, N_STATES } state_t;

typedef enum {
    TICK,
    SYNC_NOW,
    SYNC_NOW_OTHER,
    WANT_START,
    WANT_UNKNOWN_KEY,
    WANT_NO_KEYS,
    WANT_SCHEDULE,
    WANT_MANUAL,
    WANT_REASON_0,
    WANT_REASON_6,
    WANT_NO_CLOCK,
    DONE_MATCHING,
    DONE_OTHER_CALL,
    DONE_OTHER_ADAPTER,
    N_INPUTS
} input_t;

typedef struct {
    uint16_t type;
    uint8_t reason;
} cell_t;

enum { NOW = KSFX_T0, BUSY_CALL = 7, NONE = 0 };

static const cell_t k_started_schedule = {KEYSYNC_STARTED, KEYSYNC_REASON_SCHEDULE};
static const cell_t k_started_manual = {KEYSYNC_STARTED, KEYSYNC_REASON_MANUAL};
static const cell_t k_started_start = {KEYSYNC_STARTED, KEYSYNC_REASON_START};
static const cell_t k_started_unknown = {KEYSYNC_STARTED, KEYSYNC_REASON_UNKNOWN_KEY};
static const cell_t k_started_no_keys = {KEYSYNC_STARTED, KEYSYNC_REASON_NO_KEYS};
static const cell_t k_asked = {KEYSYNC_ASKED, KEYSYNC_REASON_MANUAL};
static const cell_t k_ended = {KEYSYNC_ENDED, 0};
static const cell_t k_nothing = {NONE, 0};

static ev_t g_out[KEYSYNC_MAX_EMIT];

static keysync_slice_t state(state_t which) {
    keysync_slice_t s;
    memset(&s, 0, sizeof s);
    if (which == FRESH) {
        return s;
    }
    s.last_call = BUSY_CALL - 1;
    s.started_utc = which == KEYS_MINUTE_OLD ? NOW - 62 : NOW - 11;
    s.last_ok_utc = which == KEYS_MINUTE_OLD ? NOW - 61 : NOW - 10;
    s.asked = which == ASKED;
    if (which == BUSY) {
        s.last_call = BUSY_CALL;
        s.in_flight = BUSY_CALL;
        s.last_ok_utc = NOW - 4000;
    }
    if (which == BACKING_OFF) {
        s.failures = 2;
        s.started_utc = NOW - 100;
        s.last_failure_utc = NOW - 99;
        s.last_ok_utc = NOW - 2000;
    }
    return s;
}

static ev_t input(input_t which) {
    static const uint8_t reasons[] = {KEYSYNC_REASON_START,  KEYSYNC_REASON_UNKNOWN_KEY, KEYSYNC_REASON_NO_KEYS,
                                      KEYSYNC_REASON_SCHEDULE, KEYSYNC_REASON_MANUAL,    0, 6};
    if (which == TICK) {
        return ksfx_tick(NOW);
    }
    if (which == SYNC_NOW || which == SYNC_NOW_OTHER) {
        return ksfx_sync_now(which == SYNC_NOW ? CLUB_ADAPTER_ACCESS : CLUB_ADAPTER_ICASH);
    }
    if (which >= WANT_START && which <= WANT_REASON_6) {
        return ksfx_wanted(NOW, reasons[which - WANT_START]);
    }
    if (which == WANT_NO_CLOCK) {
        return ksfx_wanted(0, KEYSYNC_REASON_START);
    }
    ev_t done = ksfx_done(which == DONE_OTHER_CALL ? BUSY_CALL + 1 : BUSY_CALL, CLUB_NET_OK, 200, 0, NOW);
    if (which == DONE_OTHER_ADAPTER) {
        done.p.b[offsetof(club_net_done_t, adapter)] = CLUB_ADAPTER_D1;
    }
    return done;
}

static const cell_t *expected(state_t s, input_t in) {
    bool busy = s == BUSY;
    if (in == TICK) {
        return s == FRESH ? &k_started_schedule : s == ASKED ? &k_started_manual : &k_nothing;
    }
    if (in == SYNC_NOW) {
        return busy || s == ASKED ? &k_nothing : &k_asked;
    }
    if (in == WANT_START) {
        return busy ? &k_nothing : &k_started_start;
    }
    if (in == WANT_UNKNOWN_KEY || in == WANT_NO_KEYS) {
        bool may = s == FRESH || s == KEYS_MINUTE_OLD;
        return !may ? &k_nothing : in == WANT_UNKNOWN_KEY ? &k_started_unknown : &k_started_no_keys;
    }
    if (in == DONE_MATCHING) {
        return busy ? &k_ended : &k_nothing;
    }
    return &k_nothing;
}

static void check_cell(ctest_t *t, state_t s, input_t in) {
    keysync_slice_t slice = state(s);
    ev_t cmd = input(in);
    const cell_t *want = expected(s, in);
    size_t n = ksfx_react(&slice, &cmd, g_out, KEYSYNC_MAX_EMIT);
    size_t want_n = want->type == NONE ? 0 : want->type == KEYSYNC_STARTED ? 2 : 1;
    CHECK_EQ_U64(t, s * 100 + in * 1000 + n, s * 100 + in * 1000 + want_n);
    if (n == 0 || n != want_n) {
        return;
    }
    CHECK_EQ_U64(t, g_out[0].h.type, want->type);
    if (want->type == KEYSYNC_STARTED) {
        CHECK_EQ_U64(t, g_out[0].p.b[offsetof(keysync_started_t, reason)], want->reason);
        CHECK_EQ_U64(t, g_out[1].h.type, CLUB_NET_WANTED);
    }
    if (want->type == KEYSYNC_ASKED) {
        CHECK_EQ_U64(t, g_out[0].p.b[offsetof(keysync_asked_t, reason)], want->reason);
    }
}

static void t_every_state_and_input_gives_the_table_output(ctest_t *t) {
    for (int s = 0; s < N_STATES; s++) {
        for (int in = 0; in < N_INPUTS; in++) {
            check_cell(t, (state_t)s, (input_t)in);
        }
    }
}

static void t_start_emits_started_then_net_wanted_with_the_fetch_argument(ctest_t *t) {
    keysync_slice_t s = state(KEYS_MINUTE_OLD);
    ev_t cmd = ksfx_wanted(NOW, KEYSYNC_REASON_UNKNOWN_KEY);
    keysync_started_t started;
    club_net_wanted_t wanted;
    keywire_fetch_arg_t arg;
    cmd.h.corr = 41;
    cmd.h.mono_ms = 9000;
    CHECK_EQ_U64(t, ksfx_react(&s, &cmd, g_out, KEYSYNC_MAX_EMIT), 2);
    CHECK(t, ev_get(&g_out[0], keysync_type(KEYSYNC_STARTED), &started, sizeof started));
    CHECK_EQ_U64(t, started.call, BUSY_CALL);
    CHECK_EQ_I64(t, started.started_utc, NOW);
    CHECK_EQ_U64(t, g_out[1].h.type, CLUB_NET_WANTED);
    memcpy(&wanted, g_out[1].p.b, sizeof wanted);
    memcpy(&arg, wanted.arg, sizeof arg);
    CHECK_EQ_U64(t, wanted.call, BUSY_CALL);
    CHECK_EQ_U64(t, wanted.op, KEYWIRE_OP_FETCH);
    CHECK_EQ_U64(t, wanted.adapter, CLUB_ADAPTER_ACCESS);
    CHECK_EQ_U64(t, wanted.deadline_ms, 10000);
    CHECK_EQ_U64(t, wanted.reserved + wanted.reserved2, 0);
    CHECK_EQ_I64(t, arg.started_utc, NOW);
    CHECK_EQ_U64(t, g_out[0].h.corr + g_out[1].h.corr, 82);
    CHECK_EQ_U64(t, g_out[1].h.mono_ms, 9000);
}

static void t_call_numbers_skip_zero_after_the_last(ctest_t *t) {
    keysync_slice_t s;
    ev_t tick = ksfx_tick(NOW);
    memset(&s, 0, sizeof s);
    s.last_call = UINT32_MAX;
    CHECK_EQ_U64(t, ksfx_react(&s, &tick, g_out, KEYSYNC_MAX_EMIT), 2);
    CHECK_EQ_U64(t, g_out[0].p.b[0], 1);
    CHECK_EQ_U64(t, g_out[1].p.b[0], 1);
    s.last_call = UINT32_MAX - 1;
    CHECK_EQ_U64(t, ksfx_react(&s, &tick, g_out, KEYSYNC_MAX_EMIT), 2);
    CHECK_EQ_U64(t, ((keysync_started_t *)(void *)g_out[0].p.b)->call, UINT32_MAX);
}

static void t_ended_carries_the_outcome_and_the_parse_result(ctest_t *t) {
    keysync_slice_t s = state(BUSY);
    ev_t done = ksfx_done(BUSY_CALL, CLUB_NET_BAD_ANSWER, 200, 45, NOW + 3);
    keysync_ended_t ended;
    keywire_done_t result = {1, 2, 3, KEYWIRE_E_SHAPE, {0}};
    memcpy(done.p.b + offsetof(club_net_done_t, arg), &result, sizeof result);
    CHECK_EQ_U64(t, ksfx_react(&s, &done, g_out, KEYSYNC_MAX_EMIT), 1);
    CHECK(t, ev_get(&g_out[0], keysync_type(KEYSYNC_ENDED), &ended, sizeof ended));
    CHECK_EQ_U64(t, ended.call, BUSY_CALL);
    CHECK_EQ_U64(t, ended.outcome, CLUB_NET_BAD_ANSWER);
    CHECK_EQ_U64(t, ended.n_keys, 1);
    CHECK_EQ_U64(t, ended.n_skipped, 2);
    CHECK_EQ_U64(t, ended.n_dropped, 3);
    CHECK_EQ_U64(t, ended.doc_rc, KEYWIRE_E_SHAPE);
    CHECK_EQ_U64(t, ended.http_status, 200);
    CHECK_EQ_U64(t, ended.retry_after_s, 45);
    CHECK_EQ_I64(t, ended.ended_utc, NOW + 3);
    CHECK_EQ_U64(t, ended.reserved + ended.reserved2[0] + ended.reserved2[1], 0);
}

static void t_malformed_inputs_and_slices_give_nothing(ctest_t *t) {
    keysync_slice_t s = state(FRESH);
    ev_t tick = ksfx_tick(NOW);
    const void *no_slice[] = {NULL};
    rx_emit_t emit = {g_out, 0, KEYSYNC_MAX_EMIT};
    tick.h.ver = 2;
    CHECK_EQ_U64(t, ksfx_react(&s, &tick, g_out, KEYSYNC_MAX_EMIT), 0);
    tick.h.ver = 1;
    CHECK_EQ_U64(t, ksfx_react(&s, NULL, g_out, KEYSYNC_MAX_EMIT), 0);
    keysync_react(no_slice, &tick, &emit);
    keysync_react(NULL, &tick, &emit);
    CHECK_EQ_U64(t, emit.n, 0);
    tick.h.type = KEYSYNC_ENDED;
    CHECK_EQ_U64(t, ksfx_react(&s, &tick, g_out, KEYSYNC_MAX_EMIT), 0);
    tick = ksfx_tick(0);
    CHECK_EQ_U64(t, ksfx_react(&s, &tick, g_out, KEYSYNC_MAX_EMIT), 0);
    tick = ksfx_tick(-5);
    CHECK_EQ_U64(t, ksfx_react(&s, &tick, g_out, KEYSYNC_MAX_EMIT), 0);
}

static void t_a_full_emit_buffer_is_marked_as_overflow(ctest_t *t) {
    keysync_slice_t s = state(FRESH);
    ev_t tick = ksfx_tick(NOW);
    CHECK_EQ_U64(t, ksfx_react(&s, &tick, g_out, 1), 2);
    CHECK_EQ_U64(t, g_out[0].h.type, KEYSYNC_STARTED);
}

CTEST_SUITE("keysync_react",
            {"every_state_and_input_gives_the_table_output", t_every_state_and_input_gives_the_table_output},
            {"start_emits_started_then_net_wanted_with_the_fetch_argument",
             t_start_emits_started_then_net_wanted_with_the_fetch_argument},
            {"call_numbers_skip_zero_after_the_last", t_call_numbers_skip_zero_after_the_last},
            {"ended_carries_the_outcome_and_the_parse_result", t_ended_carries_the_outcome_and_the_parse_result},
            {"malformed_inputs_and_slices_give_nothing", t_malformed_inputs_and_slices_give_nothing},
            {"a_full_emit_buffer_is_marked_as_overflow", t_a_full_emit_buffer_is_marked_as_overflow})
