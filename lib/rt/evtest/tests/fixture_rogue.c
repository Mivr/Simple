#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evtest/tests/fixture.h"

static void emit_added(ev_out *out, uint32_t counter, int64_t total) {
    counts_added added = {.ticket = 1, .counter = counter, .total = total};
    fixture_emit(out, COUNTS_ADDED, &added, sizeof added);
}

static void act_none(ev_out *out, uint16_t arg) {
    (void)out;
    (void)arg;
}

static void act_three(ev_out *out, uint16_t arg) {
    for (uint32_t index = 0; index < 3; index++) emit_added(out, 1 + index, (int64_t)arg + index);
}

static void act_undeclared(ev_out *out, uint16_t arg) {
    (void)arg;
    ev_reserve(out, COUNTS_REFUSED, sizeof(counts_refused));
}

static void act_bad_value(ev_out *out, uint16_t arg) {
    emit_added(out, FIXTURE_COUNTERS + 1u, arg);
}

static void act_touch_state(ev_out *out, uint16_t arg) {
    (void)out;
    fixture_totals.changes += arg + 1u;
}

static void act_open(ev_out *out, uint16_t arg) {
    (void)arg;
    ev_reserve(out, COUNTS_ADDED, sizeof(counts_added));
}

static void act_stray(ev_out *out, uint16_t arg) {
    unsigned char *place = ev_reserve(out, COUNTS_ADDED, sizeof(counts_added));
    if (place == NULL) return;
    place[sizeof(counts_added) + arg % FIXTURE_STRAY_REACH] = 0x5A;
    ev_commit(out);
}

static void act_scratch(ev_out *out, uint16_t arg) {
    uint32_t bytes = 0;
    unsigned char *scratch = ev_scratch(out, &bytes);
    int64_t total = 3;
    if (scratch != NULL && bytes == FIXTURE_ROGUE_SCRATCH) total = scratch[0] == 0 ? 1 : 2;
    if (scratch != NULL && bytes > 0) scratch[0] = 1;
    emit_added(out, 1, total + arg);
}

typedef void (*act_fn)(ev_out *out, uint16_t arg);

static const act_fn acts[] = {act_none, act_three, act_undeclared, act_bad_value, act_touch_state, act_open,
                              act_stray, act_scratch};

static void rogue_on_poke(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    counts_poke event;
    memcpy(&event, payload, sizeof event);
    (void)view;
    (void)head;
    if (event.act <= POKE_HIGH) acts[event.act](out, event.arg);
}

static const ev_emit rogue_emits[] = {{.kind = COUNTS_ADDED, .most = 3, .entry = &evtest_counts_added_entry}};

static const ev_handler rogue_handlers[] = {
    {.kind = COUNTS_POKE, .least = sizeof(counts_poke), .entry = &counts_poke_entry, .handle = rogue_on_poke,
     .emits = rogue_emits, .emit_count = 1},
};

const ev_module counts_rogue_module = {.name = "counts.rogue", .handlers = rogue_handlers, .handler_count = 1,
                                       .scratch_bytes = FIXTURE_ROGUE_SCRATCH};
