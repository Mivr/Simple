#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/demo_tally/counts/counts_members/src/counts_members_glue.h"

static void counts_members_thunk_caller_ask(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                            ev_out *out) {
    caller_ask event;
    memcpy(&event, payload, sizeof event);
    counts_members_on_caller_ask(view, head, &event, out);
}

static void counts_members_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                         ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    counts_members_on_started(view, head, &event, out);
}

static void counts_members_members_thunk_known(void *state, const ev_head *head, const unsigned char *payload) {
    caller_known event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    counts_members_members_on_known(state, head, &event, tail);
}

static const ev_emit counts_members_caller_ask_emits[] = {
    {.kind = COUNTS_CALLER_KNOWN, .most = 1, .entry = &caller_known_entry},
    {.kind = COUNTS_CALLER_REFUSED, .most = 1, .entry = &caller_refused_entry},
};

static const ev_emit counts_members_started_emits[] = {
    {.kind = COUNTS_CALLER_KNOWN, .most = COUNTS_MEMBERS_MAX, .entry = &caller_known_entry},
};

static const ev_handler counts_members_handlers[] = {
    {.kind = COUNTS_CALLER_ASK, .least = sizeof(caller_ask), .entry = &caller_ask_entry,
     .handle = counts_members_thunk_caller_ask, .emits = counts_members_caller_ask_emits,
     .emit_count = sizeof counts_members_caller_ask_emits / sizeof counts_members_caller_ask_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = counts_members_thunk_started, .emits = counts_members_started_emits,
     .emit_count = sizeof counts_members_started_emits / sizeof counts_members_started_emits[0]},
};

static const ev_fold counts_members_members_folds[] = {
    {.kind = COUNTS_CALLER_KNOWN, .least = sizeof(caller_known), .entry = &caller_known_entry,
     .fold = counts_members_members_thunk_known},
};

static const ev_selector counts_members_selectors[] = {
    {.name = "counts.members", .offset = offsetof(counts_members_state, book), .bytes = sizeof(counts_members_book),
     .folds = counts_members_members_folds,
     .fold_count = sizeof counts_members_members_folds / sizeof counts_members_members_folds[0]},
};

static const ev_read counts_members_reads[] = {
    {.selector = "counts.members", .bytes = sizeof(counts_members_book)},
};

const ev_module counts_members_module = {
    .name = "counts.members",
    .handlers = counts_members_handlers,
    .handler_count = sizeof counts_members_handlers / sizeof counts_members_handlers[0],
    .reads = counts_members_reads,
    .read_count = sizeof counts_members_reads / sizeof counts_members_reads[0],
    .selectors = counts_members_selectors,
    .selector_count = sizeof counts_members_selectors / sizeof counts_members_selectors[0],
    .state_bytes = sizeof(counts_members_state),
};

const counts_members_book *counts_members_read_members(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(counts_members_book));
}

unsigned char *counts_members_emit_caller_known(ev_out *out, const caller_known *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, COUNTS_CALLER_KNOWN, CALLER_KNOWN_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *counts_members_emit_caller_refused(ev_out *out, const caller_refused *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, COUNTS_CALLER_REFUSED, CALLER_REFUSED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
