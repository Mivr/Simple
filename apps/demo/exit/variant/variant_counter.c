#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/exit/variant/variant.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "lib/mod/roll/catalog/roll_catalog.h"
#include "systems/demo_tally/counts/counter/counter.h"

typedef enum variant_kind { VARIANT_PLUS_ONE = 1, VARIANT_UNDECLARED, VARIANT_STRAY, VARIANT_RAW } variant_kind;

static bool total_fits(int64_t total) {
    return total >= -COUNTS_TOTAL_LIMIT && total <= COUNTS_TOTAL_LIMIT;
}

static void emit_payload(ev_out *out, uint16_t kind, const void *event, uint32_t bytes) {
    unsigned char *payload = ev_reserve(out, kind, bytes);
    if (payload == NULL) return;
    memcpy(payload, event, bytes);
    ev_commit(out);
}

static void refuse(ev_out *out, const counts_add *event, uint16_t reason) {
    counts_refused refused = {.ticket = event->ticket, .counter = event->counter, .reason = reason};
    emit_payload(out, COUNTS_REFUSED, &refused, sizeof refused);
}

static void add(const ev_view *view, const counts_add *event, ev_out *out, int64_t bonus) {
    const counter_totals *totals = ev_view_state(view, 0, sizeof(counter_totals));
    counts_added added = {.ticket = event->ticket, .counter = event->counter};
    if (totals == NULL) return;
    if (event->counter == 0u || event->counter > COUNTS_COUNTERS) {
        refuse(out, event, COUNTS_REFUSED_UNKNOWN);
        return;
    }
    added.total = totals->total[event->counter - 1u];
    if (!total_fits(added.total) || !total_fits(added.total + event->amount + bonus)) {
        refuse(out, event, COUNTS_REFUSED_FULL);
        return;
    }
    added.total += event->amount + bonus;
    emit_payload(out, COUNTS_ADDED, &added, sizeof added);
}

static void stray_write(const ev_view *view) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    uintptr_t place;
    if (tail == NULL || tail_bytes == 0) return;
    place = (uintptr_t)tail - VARIANT_RECEIVED_PAYLOAD_AT - VARIANT_ADD_FIXED_BYTES - 1u;
    unsigned char *byte = (unsigned char *)place;
    *byte = (unsigned char)(*byte ^ 0xFFu);
}

static void raw_write(const unsigned char *payload) {
    unsigned char *writable = (unsigned char *)(uintptr_t)payload;
    writable[offsetof(counts_add, amount)] = (unsigned char)(writable[offsetof(counts_add, amount)] ^ 0x01u);
}

static void handle(const ev_view *view, const unsigned char *payload, ev_out *out, variant_kind kind) {
    counts_add event;
    bool cheating;
    memcpy(&event, payload, sizeof event);
    cheating = event.counter == VARIANT_CHEATING_COUNTER;
    if (kind == VARIANT_UNDECLARED && event.counter == VARIANT_REFUSING_COUNTER) {
        emit_payload(out, COUNTS_ADD, &event, sizeof event);
        return;
    }
    if (kind == VARIANT_STRAY && cheating) stray_write(view);
    if (kind == VARIANT_RAW && cheating) raw_write(payload);
    add(view, &event, out, kind == VARIANT_PLUS_ONE ? 1 : 0);
}

static void plus_one_thunk(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)head;
    handle(view, payload, out, VARIANT_PLUS_ONE);
}

static void undeclared_thunk(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)head;
    handle(view, payload, out, VARIANT_UNDECLARED);
}

static void stray_thunk(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)head;
    handle(view, payload, out, VARIANT_STRAY);
}

static void raw_thunk(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)head;
    handle(view, payload, out, VARIANT_RAW);
}

static void totals_thunk(void *state, const ev_head *head, const unsigned char *payload) {
    counter_totals *totals = state;
    counts_added event;
    (void)head;
    memcpy(&event, payload, sizeof event);
    if (event.counter == 0u || event.counter > COUNTS_COUNTERS) return;
    totals->total[event.counter - 1u] = event.total;
    totals->changes++;
}

static const ev_emit add_emits[] = {
    {.kind = COUNTS_ADDED, .most = 1, .entry = &counts_added_entry},
    {.kind = COUNTS_REFUSED, .most = 1, .entry = &counts_refused_entry},
};

static const ev_handler plus_one_handlers[] = {
    {.kind = COUNTS_ADD, .least = sizeof(counts_add), .entry = &counts_add_entry, .handle = plus_one_thunk,
     .emits = add_emits, .emit_count = sizeof add_emits / sizeof add_emits[0]},
};

static const ev_handler undeclared_handlers[] = {
    {.kind = COUNTS_ADD, .least = sizeof(counts_add), .entry = &counts_add_entry, .handle = undeclared_thunk,
     .emits = add_emits, .emit_count = sizeof add_emits / sizeof add_emits[0]},
};

static const ev_handler stray_handlers[] = {
    {.kind = COUNTS_ADD, .least = sizeof(counts_add), .entry = &counts_add_entry, .handle = stray_thunk,
     .emits = add_emits, .emit_count = sizeof add_emits / sizeof add_emits[0]},
};

static const ev_handler raw_handlers[] = {
    {.kind = COUNTS_ADD, .least = sizeof(counts_add), .entry = &counts_add_entry, .handle = raw_thunk,
     .emits = add_emits, .emit_count = sizeof add_emits / sizeof add_emits[0]},
};

static const ev_fold totals_folds[] = {
    {.kind = COUNTS_ADDED, .least = sizeof(counts_added), .entry = &counts_added_entry, .fold = totals_thunk},
};

static const ev_selector totals_selectors[] = {
    {.name = "counts.totals", .offset = offsetof(counter_state, totals), .bytes = sizeof(counter_totals),
     .folds = totals_folds, .fold_count = sizeof totals_folds / sizeof totals_folds[0]},
};

static const ev_read totals_reads[] = {
    {.selector = "counts.totals", .bytes = sizeof(counter_totals)},
};

const ev_module variant_plus_one_module = {
    .name = "counts.counter", .handlers = plus_one_handlers, .handler_count = 1, .reads = totals_reads,
    .read_count = 1, .selectors = totals_selectors, .selector_count = 1, .state_bytes = sizeof(counter_state),
};

const ev_module variant_undeclared_module = {
    .name = "counts.counter", .handlers = undeclared_handlers, .handler_count = 1, .reads = totals_reads,
    .read_count = 1, .selectors = totals_selectors, .selector_count = 1, .state_bytes = sizeof(counter_state),
};

const ev_module variant_stray_module = {
    .name = "counts.counter", .handlers = stray_handlers, .handler_count = 1, .reads = totals_reads,
    .read_count = 1, .selectors = totals_selectors, .selector_count = 1, .state_bytes = sizeof(counter_state),
};

const ev_module variant_raw_module = {
    .name = "counts.counter", .handlers = raw_handlers, .handler_count = 1, .reads = totals_reads,
    .read_count = 1, .selectors = totals_selectors, .selector_count = 1, .state_bytes = sizeof(counter_state),
};

static void seen_thunk(void *state, const ev_head *head, const unsigned char *payload) {
    variant_seen_state *seen = state;
    (void)head;
    (void)payload;
    if (seen->presents < UINT64_MAX) seen->presents++;
}

static const ev_fold seen_folds[] = {
    {.kind = COUNTS_ROLL_PRESENT, .least = sizeof(roll_present), .entry = &roll_present_entry, .fold = seen_thunk},
};

static const ev_selector seen_selectors[] = {
    {.name = "counts.seen", .offset = 0, .bytes = sizeof(variant_seen_state), .folds = seen_folds, .fold_count = 1},
};

const ev_module variant_seen_module = {
    .name = "counts.seen", .selectors = seen_selectors, .selector_count = 1, .state_bytes = sizeof(variant_seen_state),
};
