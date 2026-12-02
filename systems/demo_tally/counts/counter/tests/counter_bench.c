#include <stdbool.h>
#include <stdint.h>

#include "systems/demo_tally/counts/counter/tests/counter_bench.h"

enum { BENCH_AREA_BYTES = 4096, BENCH_JOURNAL_BYTES = 65536 };

static _Alignas(8) unsigned char bench_area[BENCH_AREA_BYTES];
static counter_state bench_counter_state;
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL_BYTES];
static evtest_kit kit;

static const ev_instance bench_instances[] = {
    {.module = &counter_module, .state = &bench_counter_state, .state_bytes = sizeof bench_counter_state},
};

static const ev_subsystem bench_subsystem = {
    .name = "counts", .catalog = &counts_catalog, .instances = bench_instances, .instance_count = 1};

bool counter_bench_open(void) {
    evtest_config config = {.system_name = "demo_tally", .subsystem = &bench_subsystem, .module = "counts.counter",
                            .area = bench_area, .area_bytes = sizeof bench_area};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest *counter_bench_get(void) {
    return &kit.bench;
}

const counter_totals *counter_bench_totals(void) {
    return evtest_state(&kit.bench, "counts.totals", NULL);
}

evtest_rc counter_bench_deliver(uint16_t kind, const void *bytes, uint32_t length, bool stored) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = 1000, .stored = stored};
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc counter_bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = 900, .stored = stored};
    return evtest_kit_fold(&kit, &event);
}

evtest_rc counter_bench_add(uint32_t counter, int32_t amount, bool stored) {
    counts_add add = {.ticket = 7, .counter = counter, .amount = amount};
    return counter_bench_deliver(COUNTS_ADD, &add, sizeof add, stored);
}

evtest_rc counter_bench_added(uint32_t counter, int64_t total, bool stored) {
    counts_added added = {.ticket = 3, .total = total, .counter = counter};
    return counter_bench_fold(COUNTS_ADDED, &added, sizeof added, stored);
}

