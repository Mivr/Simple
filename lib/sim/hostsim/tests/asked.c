#include "lib/sim/hostsim/tests/asked.h"

#include <stddef.h>
#include <string.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/sim/hostsim/tests/wake.h"

asked_plan asked_given;
asked_state asked_desk;

clockwake_need asked_need_of(const asked_state *state) {
    clockwake_need none = {.seconds = 0, .data_time = false};
    if (state->owed > 0) return (clockwake_need){.seconds = 1, .data_time = false};
    if (state->left_s > 0) return (clockwake_need){.seconds = state->left_s, .data_time = false};
    return none;
}

static clockwake_need need_view(const ev_view *view, int64_t time_us) {
    const asked_state *state = ev_view_state(view, 0, sizeof(asked_state));
    clockwake_need none = {.seconds = 0, .data_time = false};
    (void)time_us;
    return state == NULL ? none : asked_need_of(state);
}

const clockwake_probe asked_probe = {.selector = "desk.asked", .wake_offset = offsetof(asked_state, wake_s),
                                     .need = need_view};

static void apply_tick(asked_state *state, uint32_t missed) {
    uint32_t passed = missed >= UINT32_MAX ? UINT32_MAX : missed + 1u;
    state->wake_s = 0;
    if (state->owed > 0) {
        state->owed--;
        state->acts++;
        return;
    }
    if (asked_given.period_s == 0) return;
    state->left_s = passed >= state->left_s ? 0 : state->left_s - passed;
    if (state->left_s > 0) return;
    state->acts++;
    state->left_s = asked_given.period_s;
}

static void apply_start(asked_state *state) {
    state->wake_s = 0;
    if (state->acts != 0 || state->left_s != 0) return;
    state->owed = asked_given.owed;
    state->left_s = asked_given.period_s;
}

static asked_state state_of(const ev_view *view) {
    const asked_state *state = ev_view_state(view, 0, sizeof(asked_state));
    asked_state none = {0, 0, 0, 0};
    return state == NULL ? none : *state;
}

static void on_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    asked_state after = state_of(view);
    clock_tick tick;
    (void)head;
    memcpy(&tick, payload, sizeof tick);
    apply_tick(&after, tick.missed);
    if (asked_given.forget) return;
    (void)clockwake_after_tick(out, WAKE_WAKE, asked_need_of(&after), &tick);
}

static void on_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    asked_state after = state_of(view);
    (void)head;
    (void)payload;
    apply_start(&after);
    (void)clockwake_after_start(out, WAKE_WAKE, asked_need_of(&after));
}

static void fold_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick tick;
    (void)head;
    memcpy(&tick, payload, sizeof tick);
    apply_tick(state, tick.missed);
}

static void fold_wake(void *state, const ev_head *head, const unsigned char *payload) {
    asked_state *current = state;
    clock_wake wake;
    (void)head;
    memcpy(&wake, payload, sizeof wake);
    current->wake_s = clockwake_fold(current->wake_s, &wake);
}

static void fold_started(void *state, const ev_head *head, const unsigned char *payload) {
    (void)head;
    (void)payload;
    apply_start(state);
}

static const ev_emit wake_emits[] = {{.kind = WAKE_WAKE, .most = 1, .entry = &clock_wake_entry}};

static const ev_handler asked_handlers[] = {
    {.kind = WAKE_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .handle = on_tick,
     .emits = wake_emits, .emit_count = 1},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .handle = on_started,
     .emits = wake_emits, .emit_count = 1},
};

static const ev_fold asked_folds[] = {
    {.kind = WAKE_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = fold_tick},
    {.kind = WAKE_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry, .fold = fold_wake},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = fold_started},
};

static const ev_selector asked_selectors[] = {
    {.name = "desk.asked", .offset = 0, .bytes = sizeof(asked_state), .folds = asked_folds, .fold_count = 3},
};

static const ev_read asked_reads[] = {{.selector = "desk.asked", .bytes = sizeof(asked_state)}};

const ev_module asked_module = {.name = "desk.asked", .handlers = asked_handlers, .handler_count = 2,
                                .reads = asked_reads, .read_count = 1, .selectors = asked_selectors,
                                .selector_count = 1, .state_bytes = sizeof(asked_state)};
