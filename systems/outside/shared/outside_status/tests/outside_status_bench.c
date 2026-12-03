#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/shared/outside_status/tests/outside_status_bench.h"

enum { BENCH_AREA_BYTES = 65536, BENCH_JOURNAL_BYTES = 262144, BENCH_SYSTEM_NUMBER = 3 };

static _Alignas(8) unsigned char bench_area[BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL_BYTES];
static outside_status_state bench_state;
static evtest_kit kit;

static const ev_subsystem bench_subsystems[] = {
    {.name = "icash", .catalog = &icash_catalog},
    {.name = "d1", .catalog = &d1_catalog},
    {.name = "viva", .catalog = &viva_catalog},
    {.name = "sync", .catalog = &sync_catalog},
};

static const ev_instance bench_shared[] = {
    {.module = &outside_status_module, .state = &bench_state, .state_bytes = sizeof bench_state},
};

static void describe(void) {
    memset(&kit, 0, sizeof kit);
    kit.bench.config = (evtest_config){.system_name = "outside", .area = bench_area, .area_bytes = sizeof bench_area,
                                       .system_number = BENCH_SYSTEM_NUMBER};
    kit.bench.system = (ev_system){.name = "outside", .subsystems = bench_subsystems,
                                   .subsystem_count = sizeof bench_subsystems / sizeof bench_subsystems[0],
                                   .shared = bench_shared, .shared_count = 1, .step_bytes = BENCH_AREA_BYTES};
    kit.bench.systems[0] = &kit.bench.system;
    kit.bench.application = (ev_application){.name = "bench", .systems = kit.bench.systems, .system_count = 1};
    kit.bench.instance = EVPLAN_NONE;
    kit.bench.next_seq = 1;
    kit.extra = (evtest_kit_config){.journal = bench_journal, .journal_bytes = sizeof bench_journal};
}

bool outside_status_bench_open(void) {
    evplan_args args = {.application = &kit.bench.application, .mode = EVWIRE_BENCH,
                        .tables = {.kinds = kit.bench.kinds, .kind_cap = EVTEST_MAX_KINDS, .refs = kit.bench.refs,
                                   .ref_cap = EVTEST_MAX_REFS, .instances = kit.bench.instances,
                                   .instance_cap = EVTEST_MAX_INSTANCES}};
    describe();
    return evplan_build(&kit.bench.plan, &args, NULL) == EVPLAN_OK;
}

bool outside_status_bench_reset(void) {
    static bool opened;
    if (!opened) {
        opened = outside_status_bench_open();
        return opened;
    }
    kit.journal_used = 0;
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

evtest_kit *outside_status_bench_kit(void) {
    return &kit;
}

const outside_status_status *outside_status_bench_state(void) {
    return evtest_state(&kit.bench, "outside.status", NULL);
}

const outside_status_adapter *outside_status_bench_adapter(unsigned adapter) {
    return outside_status_adapter_of(outside_status_bench_state(), adapter);
}

evtest_rc outside_status_bench_fold_at(uint16_t kind, const void *bytes, uint32_t length, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = time_us, .stored = true};
    return evtest_kit_fold(&kit, &event);
}

evtest_rc outside_status_bench_fold_checked(uint16_t kind, const void *bytes, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = BENCH_NOW_S * (int64_t)BENCH_MICROSECONDS,
                          .stored = false};
    return evtest_kit_fold(&kit, &event);
}

evtest_rc outside_status_bench_preset(const outside_status_status *image) {
    return evtest_kit_preset(&kit, "outside.status", image, sizeof *image);
}

int64_t outside_status_bench_us(int64_t seconds) {
    return seconds * BENCH_MICROSECONDS;
}
