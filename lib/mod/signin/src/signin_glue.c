#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/signin/src/signin_glue.h"

static void signin_thunk_received(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    http_received event;
    memcpy(&event, payload, sizeof event);
    signin_on_received(view, head, &event, out);
}

static void signin_thunk_refused(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    http_refused event;
    memcpy(&event, payload, sizeof event);
    signin_on_refused(view, head, &event, out);
}

static void signin_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    signin_on_tick(view, head, &event, out);
}

static void signin_keys_thunk_issuer(void *state, const ev_head *head, const unsigned char *payload) {
    signin_issuer event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    signin_keys_on_issuer(state, head, &event, tail);
}

static void signin_keys_thunk_fetched(void *state, const ev_head *head, const unsigned char *payload) {
    signin_keys_fetched event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    signin_keys_on_fetched(state, head, &event, tail);
}

static void signin_keys_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    signin_keys_on_tick(state, head, &event);
}

static void signin_keys_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    signin_keys_on_started(state, head, &event);
}

static void signin_limiter_thunk_received(void *state, const ev_head *head, const unsigned char *payload) {
    http_received event;
    memcpy(&event, payload, sizeof event);
    signin_limiter_on_received(state, head, &event);
}

static void signin_limiter_thunk_refused(void *state, const ev_head *head, const unsigned char *payload) {
    http_refused event;
    memcpy(&event, payload, sizeof event);
    signin_limiter_on_refused(state, head, &event);
}

static void signin_limiter_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    signin_limiter_on_tick(state, head, &event);
}

static void signin_limiter_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    signin_limiter_on_started(state, head, &event);
}

static void signin_limiter_thunk_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    signin_limiter_on_wake(state, head, &event);
}

static const ev_entry *const signin_slots[] = {&http_received_entry,       &http_refused_entry,
                                               &clock_tick_entry,          &signin_issuer_entry,
                                               &signin_keys_fetched_entry, &signin_keys_wanted_entry,
                                               &io_line_entry,             &clock_wake_entry};

static const ev_emit signin_received_emits[] = {
    {.kind = SIGNIN_SLOT_WANTED, .most = 1, .entry = &signin_keys_wanted_entry},
    {.kind = SIGNIN_SLOT_LINE, .most = 1, .entry = &io_line_entry},
    {.kind = SIGNIN_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit signin_refused_emits[] = {
    {.kind = SIGNIN_SLOT_WANTED, .most = 1, .entry = &signin_keys_wanted_entry},
    {.kind = SIGNIN_SLOT_LINE, .most = 1, .entry = &io_line_entry},
    {.kind = SIGNIN_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit signin_tick_emits[] = {
    {.kind = SIGNIN_SLOT_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler signin_handlers[] = {
    {.kind = SIGNIN_SLOT_RECEIVED, .least = sizeof(http_received), .entry = &http_received_entry,
     .handle = signin_thunk_received, .emits = signin_received_emits,
     .emit_count = sizeof signin_received_emits / sizeof signin_received_emits[0]},
    {.kind = SIGNIN_SLOT_REFUSED, .least = sizeof(http_refused), .entry = &http_refused_entry,
     .handle = signin_thunk_refused, .emits = signin_refused_emits,
     .emit_count = sizeof signin_refused_emits / sizeof signin_refused_emits[0]},
    {.kind = SIGNIN_SLOT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .handle = signin_thunk_tick,
     .emits = signin_tick_emits, .emit_count = sizeof signin_tick_emits / sizeof signin_tick_emits[0]},
};

static const ev_fold signin_keys_folds[] = {
    {.kind = SIGNIN_SLOT_ISSUER, .least = sizeof(signin_issuer), .entry = &signin_issuer_entry,
     .fold = signin_keys_thunk_issuer},
    {.kind = SIGNIN_SLOT_FETCHED, .least = sizeof(signin_keys_fetched), .entry = &signin_keys_fetched_entry,
     .fold = signin_keys_thunk_fetched},
    {.kind = SIGNIN_SLOT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = signin_keys_thunk_tick},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = signin_keys_thunk_started},
};

static const ev_fold signin_limiter_folds[] = {
    {.kind = SIGNIN_SLOT_RECEIVED, .least = sizeof(http_received), .entry = &http_received_entry,
     .fold = signin_limiter_thunk_received},
    {.kind = SIGNIN_SLOT_REFUSED, .least = sizeof(http_refused), .entry = &http_refused_entry,
     .fold = signin_limiter_thunk_refused},
    {.kind = SIGNIN_SLOT_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = signin_limiter_thunk_tick},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = signin_limiter_thunk_started},
    {.kind = SIGNIN_SLOT_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry,
     .fold = signin_limiter_thunk_wake},
};

static const ev_selector signin_selectors[] = {
    {.name = "signin.keys", .offset = offsetof(signin_state, keys), .bytes = sizeof(signin_store),
     .folds = signin_keys_folds, .fold_count = sizeof signin_keys_folds / sizeof signin_keys_folds[0]},
    {.name = "signin.limiter", .offset = offsetof(signin_state, limiter), .bytes = sizeof(signin_limiter),
     .folds = signin_limiter_folds, .fold_count = sizeof signin_limiter_folds / sizeof signin_limiter_folds[0]},
};

static const ev_read signin_reads[] = {
    {.selector = "signin.limiter", .bytes = sizeof(signin_limiter)},
    {.selector = "signin.keys", .bytes = sizeof(signin_store)},
};

const ev_module signin_module = {
    .name = "signin.check",
    .handlers = signin_handlers,
    .handler_count = sizeof signin_handlers / sizeof signin_handlers[0],
    .reads = signin_reads,
    .read_count = sizeof signin_reads / sizeof signin_reads[0],
    .selectors = signin_selectors,
    .selector_count = sizeof signin_selectors / sizeof signin_selectors[0],
    .slots = signin_slots,
    .slot_count = sizeof signin_slots / sizeof signin_slots[0],
    .state_bytes = sizeof(signin_state),
    .scratch_bytes = sizeof(signin_scratch),
};

const signin_limiter *signin_read_limiter(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(signin_limiter));
}

const signin_store *signin_read_keys(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(signin_store));
}

bool signin_emit_keys_wanted(ev_out *out, const signin_keys_wanted *event) {
    unsigned char *payload = ev_reserve(out, SIGNIN_SLOT_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *signin_emit_line(ev_out *out, const io_line *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, SIGNIN_SLOT_LINE, IO_LINE_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
