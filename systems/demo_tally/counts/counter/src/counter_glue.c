#include <stddef.h>
#include <string.h>

#include "systems/demo_tally/counts/counter/src/counter_glue.h"

static void counter_thunk_add(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    counts_add event;
    memcpy(&event, payload, sizeof event);
    counter_on_add(view, head, &event, out);
}

static void counter_thunk_ask_add(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    counts_ask_add event;
    memcpy(&event, payload, sizeof event);
    counter_on_ask_add(view, head, &event, out);
}

static void counter_thunk_ask_show(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    counts_ask_show event;
    memcpy(&event, payload, sizeof event);
    counter_on_ask_show(view, head, &event, out);
}

static void counter_totals_thunk_added(void *state, const ev_head *head, const unsigned char *payload) {
    counts_added event;
    memcpy(&event, payload, sizeof event);
    counter_totals_on_added(state, head, &event);
}

static void counter_totals_thunk_answered(void *state, const ev_head *head, const unsigned char *payload) {
    counts_answered event;
    memcpy(&event, payload, sizeof event);
    counter_totals_on_answered(state, head, &event);
}

static const ev_emit counter_answered_emits[] = {
    {.kind = COUNTS_ANSWERED, .most = 1, .entry = &counts_answered_entry},
};

static const ev_emit counter_add_emits[] = {
    {.kind = COUNTS_ADDED, .most = 1, .entry = &counts_added_entry},
    {.kind = COUNTS_REFUSED, .most = 1, .entry = &counts_refused_entry},
};

static const ev_handler counter_handlers[] = {
    {.kind = COUNTS_ADD, .least = sizeof(counts_add), .entry = &counts_add_entry, .handle = counter_thunk_add,
     .emits = counter_add_emits, .emit_count = sizeof counter_add_emits / sizeof counter_add_emits[0]},
    {.kind = COUNTS_ASK_ADD, .least = sizeof(counts_ask_add), .entry = &counts_ask_add_entry,
     .handle = counter_thunk_ask_add, .emits = counter_answered_emits,
     .emit_count = sizeof counter_answered_emits / sizeof counter_answered_emits[0]},
    {.kind = COUNTS_ASK_SHOW, .least = sizeof(counts_ask_show), .entry = &counts_ask_show_entry,
     .handle = counter_thunk_ask_show, .emits = counter_answered_emits,
     .emit_count = sizeof counter_answered_emits / sizeof counter_answered_emits[0]},
};

static const ev_fold counter_totals_folds[] = {
    {.kind = COUNTS_ADDED, .least = sizeof(counts_added), .entry = &counts_added_entry,
     .fold = counter_totals_thunk_added},
    {.kind = COUNTS_ANSWERED, .least = sizeof(counts_answered), .entry = &counts_answered_entry,
     .fold = counter_totals_thunk_answered},
};

static const ev_selector counter_selectors[] = {
    {.name = "counts.totals", .offset = offsetof(counter_state, totals), .bytes = sizeof(counter_totals),
     .folds = counter_totals_folds, .fold_count = sizeof counter_totals_folds / sizeof counter_totals_folds[0]},
};

static const ev_read counter_reads[] = {
    {.selector = "counts.totals", .bytes = sizeof(counter_totals)},
};

const ev_module counter_module = {
    .name = "counts.counter",
    .handlers = counter_handlers,
    .handler_count = sizeof counter_handlers / sizeof counter_handlers[0],
    .reads = counter_reads,
    .read_count = sizeof counter_reads / sizeof counter_reads[0],
    .selectors = counter_selectors,
    .selector_count = sizeof counter_selectors / sizeof counter_selectors[0],
    .state_bytes = sizeof(counter_state),
};

const counter_totals *counter_read_totals(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(counter_totals));
}

bool counter_emit_added(ev_out *out, const counts_added *event) {
    unsigned char *payload = ev_reserve(out, COUNTS_ADDED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool counter_emit_refused(ev_out *out, const counts_refused *event) {
    unsigned char *payload = ev_reserve(out, COUNTS_REFUSED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool counter_emit_answered(ev_out *out, const counts_answered *event) {
    unsigned char *payload = ev_reserve(out, COUNTS_ANSWERED, COUNTS_ANSWERED_BYTES);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
