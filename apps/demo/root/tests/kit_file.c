#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/root/tests/kit.h"

enum { REPLAY_MEMORY_BYTES = 6291456 };

static const char FILE_NAME[] = "events.raw";
static _Alignas(16) unsigned char replay_memory[REPLAY_MEMORY_BYTES];

typedef struct {
    kit_visit_fn visit;
    void *context;
} kit_walk;

typedef struct {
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

bool kit_records(kit_visit_fn visit, void *context) {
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
    if (!kit_records(count_kind, &count)) return UINT32_MAX;
    return count.count;
}

uint64_t kit_file_bytes(void) {
    ports_kfs_t files = hostsim_files(&kit_sim, HOSTSIM_PLACE_DATA);
    uint64_t free_bytes = 0;
    if (files.ops->free_bytes(files.ctx, &free_bytes) != PORTS_KFS_OK) return 0;
    return HOSTSIM_DATA_BYTES - free_bytes;
}

static void replay_config(evreplay_config *config) {
    const evhost_config *hosting = kit_sim.config.root->host;
    memset(config, 0, sizeof *config);
    config->application = hosting->application;
    config->files = kit_sim.config.data;
    config->file_name = (core_str_t){FILE_NAME, sizeof FILE_NAME - 1u};
    config->guard = &kit_sim.guard;
    config->tables = hosting->tables;
    config->memory = replay_memory;
    config->memory_bytes = sizeof replay_memory;
    config->scratch = hosting->scratch;
    config->scratch_bytes = hosting->scratch_bytes;
    config->group_bytes = hosting->group_bytes;
    config->window_bytes = hosting->window_bytes;
    if (kit_sim.memory.wiring.store_count == 0) return;
    config->blobs = blobs_window;
    config->blob_context = &kit_sim.memory.stores;
}

bool kit_replays_same(void) {
    evreplay_config config;
    evreplay_report report;
    if (hostsim_running(&kit_sim)) return false;
    replay_config(&config);
    memset(&report, 0, sizeof report);
    kit_sim.guard.poisoned = false;
    return evreplay_run(&kit_sim.replay, &config, &report) == EVREPLAY_SAME;
}
