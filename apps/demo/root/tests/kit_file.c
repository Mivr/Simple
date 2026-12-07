#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/root/tests/kit.h"

typedef struct kit_walk {
    kit_visit_fn visit;
    void *context;
} kit_walk;

typedef struct kit_count {
    uint16_t system;
    uint16_t kind;
    uint32_t count;
} kit_count;

static bool step(void *context, const rawfile_record *record) {
    kit_walk *walk = context;
    kit_record seen = {.system = record->system, .kind = record->head.kind, .type = (uint8_t)record->type,
                       .bytes = record->size,
                       .payload_bytes = record->head.len, .payload = record->payload};
    if (record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED) seen.kind = 0;
    return walk->visit(walk->context, &seen);
}

bool demo_root_kit_records(kit_visit_fn visit, void *context) {
    kit_walk walk = {.visit = visit, .context = context};
    return hostsim_records(&kit_sim, step, &walk) == RAWFILE_OK;
}

static bool count_kind(void *context, const kit_record *record) {
    kit_count *count = context;
    bool event = record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED;
    if (event && record->system == count->system && record->kind == count->kind) count->count++;
    return true;
}

uint32_t kit_kinds_in_file(uint16_t system, uint16_t kind) {
    kit_count count = {.system = system, .kind = kind, .count = 0};
    if (!demo_root_kit_records(count_kind, &count)) return UINT32_MAX;
    return count.count;
}

uint64_t demo_root_kit_file_bytes(void) {
    ports_kfs_t files = hostsim_files(&kit_sim, HOSTSIM_PLACE_DATA);
    uint64_t free_bytes = 0;
    if (files.ops->free_bytes(files.ctx, &free_bytes) != PORTS_KFS_OK) return 0;
    return HOSTSIM_DATA_BYTES - free_bytes;
}

bool kit_replays_same(void) {
    evreplay_report report;
    if (hostsim_running(&kit_sim)) return false;
    memset(&report, 0, sizeof report);
    return hostsim_replay(&kit_sim, &report) == EVREPLAY_SAME;
}
