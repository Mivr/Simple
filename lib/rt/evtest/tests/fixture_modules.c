#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evtest/tests/fixture.h"

bool fixture_emit(ev_out *out, uint16_t kind, const void *fixed, uint32_t bytes) {
    unsigned char *place = ev_reserve(out, kind, bytes);
    if (place == NULL) return false;
    memcpy(place, fixed, bytes);
    ev_commit(out);
    return true;
}

static void refuse(ev_out *out, const counts_add *event, uint32_t reason) {
    counts_refused refused = {.ticket = event->ticket, .counter = event->counter, .reason = reason, .reserved = 0};
    fixture_emit(out, COUNTS_REFUSED, &refused, sizeof refused);
}

static void decide(ev_out *out, const counts_add *event, const counts_totals *totals) {
    counts_added added = {.ticket = event->ticket, .counter = event->counter, .total = 0};
    int64_t sum;
    if (event->counter < 1 || event->counter > FIXTURE_COUNTERS) {
        refuse(out, event, REFUSED_UNKNOWN);
        return;
    }
    sum = totals->total[event->counter - 1] + event->amount;
    if (sum > FIXTURE_LIMIT || sum < -FIXTURE_LIMIT) {
        refuse(out, event, REFUSED_FULL);
        return;
    }
    added.total = sum;
    fixture_emit(out, COUNTS_ADDED, &added, sizeof added);
}

static void counter_on_add(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    const counts_totals *totals = ev_view_state(view, 0, sizeof(counts_totals));
    counts_add event;
    memcpy(&event, payload, sizeof event);
    (void)head;
    if (totals != NULL) decide(out, &event, totals);
}

static void counter_fold_added(void *state, const ev_head *head, const unsigned char *payload) {
    counts_totals *totals = state;
    counts_added event;
    memcpy(&event, payload, sizeof event);
    if (event.counter < 1 || event.counter > FIXTURE_COUNTERS) return;
    totals->total[event.counter - 1] = event.total;
    totals->last_seq = head->seq;
    totals->last_time = head->time_us;
    totals->changes++;
}

static const ev_emit counter_emits[] = {
    {.kind = COUNTS_ADDED, .most = 1, .entry = &evtest_counts_added_entry},
    {.kind = COUNTS_REFUSED, .most = 1, .entry = &evtest_counts_refused_entry},
};

static const ev_handler counter_handlers[] = {
    {.kind = COUNTS_ADD, .least = sizeof(counts_add), .entry = &evtest_counts_add_entry, .handle = counter_on_add,
     .emits = counter_emits, .emit_count = 2},
};

static const ev_fold counter_folds[] = {
    {.kind = COUNTS_ADDED, .least = sizeof(counts_added), .entry = &evtest_counts_added_entry, .fold = counter_fold_added},
};

static const ev_selector counter_selectors[] = {
    {.name = "counts.totals", .offset = 0, .bytes = sizeof(counts_totals), .folds = counter_folds, .fold_count = 1},
};

static const ev_read counter_reads[] = {{.selector = "counts.totals", .bytes = sizeof(counts_totals)}};

const ev_module counts_counter_module = {.name = "counts.counter", .handlers = counter_handlers, .handler_count = 1,
                                         .reads = counter_reads, .read_count = 1, .selectors = counter_selectors,
                                         .selector_count = 1, .state_bytes = sizeof(counts_totals)};

static void clock_fold_started(void *state, const ev_head *head, const unsigned char *payload) {
    fixture_clock_state *clock = state;
    ev_started event;
    memcpy(&event, payload, sizeof event);
    (void)head;
    clock->starts = event.starts;
}

static const ev_fold clock_folds[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = clock_fold_started},
};

static const ev_selector clock_selectors[] = {
    {.name = "fixture.starts", .offset = 0, .bytes = sizeof(fixture_clock_state), .folds = clock_folds,
     .fold_count = 1},
};

const ev_module fixture_clock_module = {.name = "fixture.clock", .selectors = clock_selectors, .selector_count = 1,
                                        .state_bytes = sizeof(fixture_clock_state)};

static void loop_on_added(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    (void)out;
}

static const ev_emit loop_emits[] = {{.kind = COUNTS_ADDED, .most = 1, .entry = &evtest_counts_added_entry}};

static const ev_handler loop_handlers[] = {
    {.kind = COUNTS_ADDED, .least = sizeof(counts_added), .entry = &evtest_counts_added_entry, .handle = loop_on_added,
     .emits = loop_emits, .emit_count = 1},
};

const ev_module counts_loop_module = {.name = "counts.loop", .handlers = loop_handlers, .handler_count = 1};
