#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evtest/tests/fixture.h"

static _Alignas(8) unsigned char fixture_area[FIXTURE_AREA_BYTES];
static _Alignas(8) unsigned char fixture_scratch[FIXTURE_SCRATCH_BYTES];
static const fixture_clock_state fixture_clock_initial = {.starts = FIXTURE_CLOCK_START};

counts_totals fixture_totals;
fixture_clock_state fixture_clock;

const ev_instance fixture_instances[] = {
    {.module = &counts_counter_module, .state = &fixture_totals, .state_bytes = sizeof fixture_totals},
    {.module = &counts_rogue_module},
};

const ev_instance fixture_shared[] = {
    {.module = &fixture_clock_module, .state = &fixture_clock, .initial = &fixture_clock_initial,
     .state_bytes = sizeof fixture_clock},
};

const ev_subsystem fixture_subsystem = {.name = "counts", .catalog = &fixture_counts_catalog,
                                        .instances = fixture_instances, .instance_count = 2};

static const ev_instance loop_instances[] = {{.module = &counts_loop_module}};

const ev_subsystem fixture_loop_subsystem = {.name = "counts", .catalog = &fixture_counts_catalog,
                                             .instances = loop_instances, .instance_count = 1};

const ev_instance fixture_overlap_shared[] = {
    {.module = &fixture_clock_module, .state = &fixture_totals, .state_bytes = sizeof(fixture_clock_state)},
};

evtest_config fixture_config(const char *module) {
    evtest_config config = {.system_name = "fixture", .subsystem = &fixture_subsystem,
                            .foreign = &fixture_foreign_catalog, .shared = fixture_shared, .shared_count = 1,
                            .module = module, .area = fixture_area, .area_bytes = sizeof fixture_area,
                            .scratch = fixture_scratch, .scratch_bytes = sizeof fixture_scratch};
    return config;
}

bool evtest_fixture_open(evtest *bench, const char *module) {
    evtest_config config = fixture_config(module);
    evwire_report report;
    return evtest_open(bench, &config, &report) == EVTEST_OK;
}

evtest_rc fixture_deliver_add(evtest *bench, uint32_t counter, int32_t amount) {
    counts_add add = {.ticket = 7, .counter = counter, .amount = amount, .reserved = 0};
    evtest_event event = {.kind = COUNTS_ADD, .len = sizeof add, .payload = &add, .time_us = 1000, .stored = false};
    return evtest_deliver(bench, &event);
}

evtest_rc fixture_fold_added(evtest *bench, uint32_t counter, int64_t total) {
    counts_added added = {.ticket = 3, .counter = counter, .total = total};
    evtest_event event = {.kind = COUNTS_ADDED, .len = sizeof added, .payload = &added, .time_us = 900,
                          .stored = false};
    return evtest_fold(bench, &event);
}

evtest_rc fixture_deliver_poke(evtest *bench, uint16_t act, uint16_t arg) {
    counts_poke poke = {.act = act, .arg = arg, .reserved = 0};
    evtest_event event = {.kind = COUNTS_POKE, .len = sizeof poke, .payload = &poke, .time_us = 2000,
                          .stored = false};
    return evtest_deliver(bench, &event);
}

const counts_totals *fixture_state(const evtest *bench) {
    uint32_t bytes = 0;
    const counts_totals *totals = evtest_state(bench, "counts.totals", &bytes);
    return bytes == sizeof(counts_totals) ? totals : NULL;
}

bool fixture_area_zero_from(const evtest *bench, uint32_t offset) {
    for (uint32_t index = offset; index < bench->config.area_bytes; index++) {
        if (bench->config.area[index] != 0) return false;
    }
    return true;
}
