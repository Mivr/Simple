#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evtest/tests/need.h"

uint32_t need_mode;
need_state need_states[1];

evtest_need need_of(const need_state *state, bool time_known) {
    evtest_need none = {.seconds = 0, .data_time = false};
    uint32_t seconds;
    if (state->owed > 0) return (evtest_need){.seconds = 1, .data_time = false};
    if (state->due_s == 0) return none;
    if (state->data_time == 0) return (evtest_need){.seconds = state->due_s, .data_time = false};
    seconds = state->due_s < NEED_DATA_CAP ? state->due_s : NEED_DATA_CAP;
    return (evtest_need){.seconds = time_known ? seconds : NEED_DATA_UNKNOWN, .data_time = true};
}

void need_apply_set(need_state *state, const need_set *order) {
    state->due_s = order->due_s;
    state->owed = order->owed;
    state->data_time = order->data_time;
}

void need_apply_tick(need_state *state, uint32_t missed) {
    uint32_t step = missed == UINT32_MAX ? UINT32_MAX : missed + 1u;
    state->wake_s = 0;
    if (state->due_s == 0) return;
    if (state->due_s <= step) {
        state->due_s = 0;
        state->expired++;
        return;
    }
    state->due_s -= step;
}

static void fold_set(void *state, const ev_head *head, const unsigned char *payload) {
    need_set order;
    (void)head;
    memcpy(&order, payload, sizeof order);
    need_apply_set(state, &order);
}

static void fold_work(void *state, const ev_head *head, const unsigned char *payload) {
    need_state *current = state;
    (void)head;
    (void)payload;
    if (current->owed > 0) current->owed--;
    current->worked++;
}

static void fold_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick tick;
    (void)head;
    memcpy(&tick, payload, sizeof tick);
    if (need_mode == NEED_MODE_TICK_HOLDS) {
        need_state *current = state;
        current->wake_s = 0;
        return;
    }
    if (need_mode != NEED_MODE_TICK_FROZEN) need_apply_tick(state, tick.missed);
}

static uint32_t wake_after(const need_state *current, uint32_t after_s) {
    uint32_t seconds = after_s == 0 ? 1u : after_s;
    if (need_mode == NEED_MODE_FOLD_MAX) return current->wake_s > seconds ? current->wake_s : seconds;
    return current->wake_s == 0 || seconds < current->wake_s ? seconds : current->wake_s;
}

static void fold_wake(void *state, const ev_head *head, const unsigned char *payload) {
    need_state *current = state;
    clock_wake wake;
    (void)head;
    memcpy(&wake, payload, sizeof wake);
    if (need_mode == NEED_MODE_FOLD_DROPS) return;
    current->wake_s = wake_after(current, wake.after_s);
}

static void fold_started(void *state, const ev_head *head, const unsigned char *payload) {
    need_state *current = state;
    (void)head;
    (void)payload;
    current->wake_s = 0;
    current->started++;
}

static void emit_wake(ev_out *out, uint32_t after_s, uint32_t from_s) {
    clock_wake wake = {.after_s = after_s, .from_s = from_s};
    unsigned char *place = ev_reserve(out, NEED_WAKE, sizeof wake);
    if (place == NULL) return;
    memcpy(place, &wake, sizeof wake);
    ev_commit(out);
}

static void emit_work(ev_out *out) {
    need_work work = {.count = 1, .reserved = 0};
    unsigned char *place = ev_reserve(out, NEED_WORK, sizeof work);
    if (place == NULL) return;
    memcpy(place, &work, sizeof work);
    ev_commit(out);
}

static need_state state_of(const ev_view *view) {
    const need_state *state = ev_view_state(view, 0, sizeof(need_state));
    need_state none = {0};
    return state == NULL ? none : *state;
}

static bool set_posts(const need_state *before, const evtest_need *need) {
    if (need_mode == NEED_MODE_SET_ALWAYS) return true;
    if (need_mode == NEED_MODE_SET_SILENT || need->seconds == 0) return false;
    return before->wake_s == 0 || need->seconds < before->wake_s;
}

static void post_set(ev_out *out, const evtest_need *need) {
    uint32_t after_s = need->data_time ? need->seconds : 1u;
    uint32_t from_s = need_mode == NEED_MODE_SET_FROM_ONE ? 1u : 0u;
    if (need_mode == NEED_MODE_SET_AFTER_TWO) after_s = 2;
    emit_wake(out, after_s, from_s);
    if (need_mode == NEED_MODE_SET_TWICE) emit_wake(out, after_s, from_s);
}

static void on_set(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    need_state before = state_of(view);
    need_state after = before;
    need_set order;
    evtest_need need;
    memcpy(&order, payload, sizeof order);
    need_apply_set(&after, &order);
    need = need_of(&after, head->time_us != INT64_MIN);
    if (set_posts(&before, &need)) post_set(out, &need);
    if (order.refuse != 0) ev_reserve(out, NEED_SET, sizeof(need_set));
}

static void post_tick(ev_out *out, const evtest_need *need, uint32_t at_s) {
    uint32_t after_s = need->seconds + (need_mode == NEED_MODE_TICK_PLUS_ONE ? 1u : 0u);
    uint32_t from_s = need_mode == NEED_MODE_TICK_FROM_ZERO ? 0u : at_s;
    if (need_mode == NEED_MODE_TICK_SILENT || need_mode == NEED_MODE_TICK_FROZEN) return;
    if (need->seconds == 0 && need_mode != NEED_MODE_TICK_ALWAYS) return;
    emit_wake(out, after_s, from_s);
    if (need_mode == NEED_MODE_TICK_TWICE) emit_wake(out, after_s, from_s);
}

static void on_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    need_state after = state_of(view);
    bool works = after.owed > 0 && need_mode != NEED_MODE_TICK_IDLE;
    clock_tick tick;
    evtest_need need;
    memcpy(&tick, payload, sizeof tick);
    if (need_mode != NEED_MODE_TICK_HOLDS) need_apply_tick(&after, tick.missed);
    if (works) after.owed--;
    need = need_of(&after, head->time_us != INT64_MIN);
    if (need_mode == NEED_MODE_TICK_WAKE_FIRST) post_tick(out, &need, tick.at_s);
    if (works) emit_work(out);
    if (need_mode != NEED_MODE_TICK_WAKE_FIRST) post_tick(out, &need, tick.at_s);
}

static void on_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    need_state after = state_of(view);
    evtest_need need;
    (void)payload;
    after.wake_s = 0;
    need = need_of(&after, head->time_us != INT64_MIN);
    if (need.seconds == 0 || need_mode == NEED_MODE_START_SILENT) return;
    emit_wake(out, need.seconds, need_mode == NEED_MODE_START_FROM_ONE ? 1u : 0u);
}

static void on_seen(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    need_state before = state_of(view);
    (void)head;
    (void)payload;
    if (need_mode == NEED_MODE_SEEN_SILENT || before.wake_s == 1) return;
    emit_wake(out, need_mode == NEED_MODE_SEEN_TWO ? 2u : 1u, 0);
}

static const ev_emit set_emits[] = {{.kind = NEED_WAKE, .most = 2, .entry = &clock_wake_entry}};

static const ev_emit tick_emits[] = {{.kind = NEED_WAKE, .most = 2, .entry = &clock_wake_entry},
                                     {.kind = NEED_WORK, .most = 1, .entry = &need_work_entry}};

static const ev_handler need_handlers[] = {
    {.kind = NEED_SET, .least = sizeof(need_set), .entry = &need_set_entry, .handle = on_set,
     .emits = set_emits, .emit_count = 1},
    {.kind = NEED_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .handle = on_tick,
     .emits = tick_emits, .emit_count = 2},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .handle = on_started,
     .emits = set_emits, .emit_count = 1},
    {.kind = NEED_SEEN, .least = sizeof(need_work), .entry = &need_seen_entry, .handle = on_seen,
     .emits = set_emits, .emit_count = 1},
};

static const ev_fold need_folds[] = {
    {.kind = NEED_SET, .least = sizeof(need_set), .entry = &need_set_entry, .fold = fold_set},
    {.kind = NEED_WORK, .least = sizeof(need_work), .entry = &need_work_entry, .fold = fold_work},
    {.kind = NEED_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = fold_tick},
    {.kind = NEED_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry, .fold = fold_wake},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = fold_started},
};

static const ev_selector need_selectors[] = {
    {.name = "need.state", .offset = 0, .bytes = sizeof(need_state), .folds = need_folds, .fold_count = 5},
};

static const ev_read need_reads[] = {{.selector = "need.state", .bytes = sizeof(need_state)}};

const ev_module need_module = {.name = "need.module", .handlers = need_handlers, .handler_count = 4,
                               .reads = need_reads, .read_count = 1, .selectors = need_selectors,
                               .selector_count = 1, .state_bytes = sizeof(need_state)};
