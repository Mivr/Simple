#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/demo_kiosk/desk/desk/tests/desk_bench.h"

enum { BENCH_AREA_BYTES = 4096, BENCH_PAYLOAD_BYTES = 64 };

static const ev_entry *const bench_foreign_entries[] = {&counts_add_entry, &counts_added_entry, &counts_refused_entry};

const ev_catalog desk_bench_foreign = {
    .name = "kiosk.foreign",
    .scope = EV_SCOPE_FOREIGN,
    .entries = bench_foreign_entries,
    .entry_count = sizeof bench_foreign_entries / sizeof bench_foreign_entries[0],
};

static _Alignas(8) unsigned char bench_area[BENCH_AREA_BYTES];
static desk_state bench_desk_state;
static evtest bench;

static const ev_instance bench_instances[] = {
    {.module = &desk_module, .state = &bench_desk_state, .state_bytes = sizeof bench_desk_state},
};

static const ev_subsystem bench_subsystem = {
    .name = "desk", .catalog = &desk_catalog, .instances = bench_instances, .instance_count = 1};

bool desk_bench_open(void) {
    evtest_config config = {.system_name = "demo_kiosk", .subsystem = &bench_subsystem, .foreign = &desk_bench_foreign,
                            .module = "desk.desk", .area = bench_area, .area_bytes = sizeof bench_area};
    evwire_report report;
    return evtest_open(&bench, &config, &report) == EVTEST_OK;
}

evtest *desk_bench_get(void) {
    return &bench;
}

const desk_book *desk_bench_book(void) {
    return evtest_state(&bench, "desk.book", NULL);
}

const desk_roster *desk_bench_roster(void) {
    return evtest_state(&bench, "desk.roster", NULL);
}

evtest_rc desk_bench_deliver(uint16_t kind, const void *bytes, uint32_t length, bool stored) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = 1000, .stored = stored};
    return evtest_deliver(&bench, &event);
}

evtest_rc desk_bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = 900, .stored = stored};
    return evtest_fold(&bench, &event);
}

static evtest_rc ask_as(const desk_ask *header, const char *label, bool stored) {
    desk_ask ask = *header;
    unsigned char payload[BENCH_PAYLOAD_BYTES] = {0};
    ask.label_bytes = (uint16_t)strlen(label);
    memcpy(payload, &ask, sizeof ask);
    memcpy(payload + sizeof ask, label, ask.label_bytes);
    return desk_bench_deliver(DESK_ASK, payload, (uint32_t)sizeof ask + ask.label_bytes, stored);
}

evtest_rc desk_bench_ask(uint32_t request, uint32_t counter, int32_t amount, const char *label) {
    desk_ask ask = {.request = request, .counter = counter, .amount = amount};
    return ask_as(&ask, label, false);
}

evtest_rc desk_bench_ask_stored(uint32_t request, uint32_t counter, int32_t amount, const char *label) {
    desk_ask ask = {.request = request, .counter = counter, .amount = amount};
    return ask_as(&ask, label, true);
}

evtest_rc desk_bench_added(uint64_t ticket, int64_t total, uint32_t counter, bool stored) {
    counts_added added = {.ticket = ticket, .total = total, .counter = counter};
    return desk_bench_deliver(DESK_BENCH_FOREIGN_ADDED, &added, sizeof added, stored);
}

evtest_rc desk_bench_refused(uint64_t ticket, uint32_t counter, uint16_t reason, bool stored) {
    counts_refused refused = {.ticket = ticket, .counter = counter, .reason = reason};
    return desk_bench_deliver(DESK_BENCH_FOREIGN_REFUSED, &refused, sizeof refused, stored);
}

evtest_rc desk_bench_fold_ask(uint32_t request, bool stored) {
    desk_ask ask = {.request = request, .counter = 1};
    return desk_bench_fold(DESK_ASK, &ask, sizeof ask, stored);
}

evtest_rc desk_bench_fold_waiting(uint32_t request, bool stored) {
    desk_waiting waiting = {.request = request};
    return desk_bench_fold(DESK_WAITING, &waiting, sizeof waiting, stored);
}

evtest_rc desk_bench_fold_answer(uint32_t request, uint16_t outcome, bool stored) {
    desk_answer answer = {.total = 1, .counter = 1, .request = request, .outcome = outcome};
    return desk_bench_fold(DESK_ANSWER, &answer, sizeof answer, stored);
}

evtest_rc desk_bench_fold_present(uint16_t system, bool stored) {
    unsigned char payload[ROLL_PRESENT_BYTES + 1] = {0};
    roll_present present = {.starts = 1, .system = system, .base = 4096, .label_bytes = 1};
    memcpy(payload, &present, sizeof present);
    payload[sizeof present] = 'x';
    return desk_bench_fold(DESK_ROLL_PRESENT, payload, sizeof payload, stored);
}

bool desk_bench_fold_outputs(void) {
    uint32_t count = evtest_output_count(&bench);
    for (uint32_t index = 0; index < count; index++) {
        ev_head head = {0};
        const unsigned char *payload = NULL;
        if (!evtest_output(&bench, index, &head, &payload)) return false;
        if (desk_bench_fold(head.kind, payload, head.len, false) != EVTEST_OK) return false;
    }
    return true;
}

bool desk_bench_output_is(uint32_t index, uint16_t kind, const void *expected, uint32_t bytes) {
    ev_head head = {0};
    const unsigned char *payload = NULL;
    if (!evtest_output(&bench, index, &head, &payload)) return false;
    return head.kind == kind && head.len == bytes && memcmp(payload, expected, bytes) == 0;
}

bool desk_bench_only_output(uint16_t kind, const void *expected, uint32_t bytes) {
    return evtest_output_count(&bench) == 1 && desk_bench_output_is(0, kind, expected, bytes);
}

bool desk_bench_bit(const uint64_t *bitmap, uint32_t request) {
    return ((bitmap[request / 64u] >> (request % 64u)) & 1u) != 0u;
}
