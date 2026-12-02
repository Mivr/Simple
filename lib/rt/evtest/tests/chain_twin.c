#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evtest/tests/chain.h"

enum {
    TWIN_KINDS = 16,
    TWIN_REFS = 32,
    TWIN_INSTANCES = 8,
    TWIN_HEAD_BYTES = 40,
    TWIN_PRESET = 0xFFFF,
    TWIN_SELECTOR_CAP = 64
};

static ev_system twin_system;
static const ev_system *twin_systems[1];
static ev_application twin_application;
static evplan twin_plan;
static evplan_kind twin_kinds[TWIN_KINDS];
static evplan_ref twin_refs[TWIN_REFS];
static evplan_instance twin_instances[TWIN_INSTANCES];
static _Alignas(8) unsigned char twin_area[CHAIN_AREA_BYTES];
static _Alignas(8) unsigned char twin_scratch[CHAIN_SCRATCH_BYTES];

bool chain_twin_open(uint32_t parts) {
    evplan_args args = {.application = &twin_application, .mode = EVWIRE_BENCH,
                        .tables = {.kinds = twin_kinds, .kind_cap = TWIN_KINDS, .refs = twin_refs,
                                   .ref_cap = TWIN_REFS, .instances = twin_instances,
                                   .instance_cap = TWIN_INSTANCES}};
    evwire_report report;
    twin_system = (ev_system){.name = "chain", .subsystems = chain_subsystem(parts, 1), .subsystem_count = 1,
                              .inputs = chain_inputs, .input_count = chain_input_count,
                              .step_bytes = CHAIN_STEP_BYTES};
    twin_systems[0] = &twin_system;
    twin_application = (ev_application){.name = "twin", .systems = twin_systems, .system_count = 1};
    memset(twin_area, 0, sizeof twin_area);
    return evplan_build(&twin_plan, &args, &report) == EVPLAN_OK;
}

const evplan *chain_twin_plan(void) {
    return &twin_plan;
}

static unsigned char *twin_place(uint16_t selector, uint32_t bytes) {
    for (uint16_t number = 0; number < evplan_instance_count(&twin_plan, 0); number++) {
        evplan_instance *instance = evplan_instance_at(&twin_plan, 0, number);
        uint16_t first = instance == NULL ? 0 : instance->first_selector;
        const ev_selector *declared;
        if (instance == NULL || instance->state == NULL || selector < first) continue;
        if (selector - first >= instance->module->selector_count) continue;
        declared = &instance->module->selectors[selector - first];
        return declared->bytes == bytes ? (unsigned char *)instance->state + declared->offset : NULL;
    }
    return NULL;
}

static uint64_t load(const unsigned char *bytes, uint32_t width) {
    uint64_t value = 0;
    for (uint32_t index = width; index > 0; index--) value = (value << 8) | bytes[index - 1u];
    return value;
}

static bool twin_apply(const unsigned char *entry, uint32_t len) {
    ev_head head = {.len = len, .kind = (uint16_t)load(entry, 2), .reserved = 0, .seq = load(entry + 24, 8),
                    .cause = load(entry + 32, 8), .time_us = (int64_t)load(entry + 8, 8)};
    unsigned char *place;
    if (head.kind != TWIN_PRESET) {
        evstep_fold(&twin_plan, 0, &head, entry + TWIN_HEAD_BYTES);
        return true;
    }
    place = twin_place((uint16_t)load(entry + 2, 2), len);
    if (place == NULL) return false;
    if (len > 0) memcpy(place, entry + TWIN_HEAD_BYTES, len);
    return true;
}

bool chain_twin_fold_journal(const unsigned char *journal, uint32_t used) {
    uint32_t offset = 0;
    evplan_clear_states(&twin_plan, 0);
    while (offset < used) {
        uint32_t len;
        uint64_t size;
        if (used - offset < TWIN_HEAD_BYTES) return false;
        len = (uint32_t)load(journal + offset + 4, 4);
        size = TWIN_HEAD_BYTES + (((uint64_t)len + 7u) / 8u) * 8u;
        if (size > used - offset || !twin_apply(journal + offset, len)) return false;
        offset += (uint32_t)size;
    }
    return true;
}

bool chain_twin_same(const evtest *bench) {
    for (uint16_t selector = 0; selector < TWIN_SELECTOR_CAP; selector++) {
        uint32_t mine = 0;
        uint32_t theirs = 0;
        const void *kit_state = evplan_state(&bench->plan, 0, selector, &mine);
        const void *twin_state = evplan_state(&twin_plan, 0, selector, &theirs);
        if (kit_state == NULL || twin_state == NULL) return kit_state == twin_state;
        if (mine != theirs || memcmp(kit_state, twin_state, mine) != 0) return false;
    }
    return true;
}

evstep_rc chain_twin_step(const evtest_event *event, uint64_t seq, evstep_result *result) {
    evstep_engine engine = {.plan = &twin_plan, .scratch = twin_scratch, .scratch_bytes = sizeof twin_scratch,
                            .check_states = true};
    evstep_input input = {.system = 0, .stored = event->stored, .origin = NULL,
                          .head = {.len = event->len, .kind = event->kind, .seq = seq, .time_us = event->time_us},
                          .payload = event->payload};
    evstep_area area = {.bytes = twin_area, .used = 0, .cap = sizeof twin_area};
    memset(twin_area, 0, sizeof twin_area);
    memset(result, 0, sizeof *result);
    return evstep_run(&engine, &input, &area, result);
}
