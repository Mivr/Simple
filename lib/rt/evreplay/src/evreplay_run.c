#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evreplay/src/evreplay_internal.h"

static bool aligned(const void *pointer) {
    return ((uintptr_t)pointer % EVREPLAY_ALIGN) == 0;
}

uint64_t evreplay_slot_bytes(uint32_t group_bytes) {
    uint64_t bytes = (uint64_t)group_bytes + RAWFILE_COMMIT_BYTES;
    return (bytes + EVREPLAY_ALIGN - 1u) / EVREPLAY_ALIGN * EVREPLAY_ALIGN;
}

static bool steps_fit(const ev_application *application, uint32_t group_bytes) {
    uint16_t index;
    for (index = 0; index < application->system_count; index++) {
        const ev_system *system = application->systems[index];
        if (system == NULL || system->step_bytes > group_bytes) return false;
    }
    return true;
}

static bool sizes_hold(const evreplay_config *config) {
    if (config->group_bytes < RAWFILE_MIN_GROUP_BYTES || config->group_bytes > RAWFILE_MAX_GROUP_BYTES) return false;
    if (config->window_bytes < RAWFILE_MIN_WINDOW_BYTES || config->window_bytes % EVREPLAY_ALIGN != 0) return false;
    return true;
}

size_t evreplay_memory_bytes(const evreplay_config *config) {
    evplan_counts counts;
    uint64_t total;
    if (config == NULL || config->application == NULL || !sizes_hold(config)) return 0;
    if (!evplan_need(config->application, &counts) || config->application->system_count > EV_MAX_SYSTEMS) return 0;
    if (config->application->systems == NULL || !steps_fit(config->application, config->group_bytes)) return 0;
    total = 2u * evreplay_slot_bytes(config->group_bytes);
    total += ((uint64_t)config->application->system_count + 1u) * config->window_bytes;
    return total > SIZE_MAX ? 0 : (size_t)total;
}

unsigned char *evreplay_walk_buffer(const evreplay *replay) {
    return replay->config.memory + evreplay_slot_bytes(replay->config.group_bytes);
}

unsigned char *evreplay_windows(const evreplay *replay) {
    return replay->config.memory + 2u * evreplay_slot_bytes(replay->config.group_bytes);
}

unsigned char *evreplay_spare(const evreplay *replay) {
    uint64_t windows = (uint64_t)replay->config.application->system_count * replay->config.window_bytes;
    return evreplay_windows(replay) + windows;
}

uint16_t evreplay_systems(const evreplay *replay) {
    return evplan_system_count(&replay->plan);
}

static bool config_holds(const evreplay_config *config) {
    if (config->memory == NULL || !aligned(config->memory) || config->guard == NULL) return false;
    if (!aligned(config->scratch) || (config->scratch == NULL && config->scratch_bytes > 0)) return false;
    if (config->file_name.ptr == NULL || config->file_name.len == 0) return false;
    return config->file_name.len <= RAWFILE_MAX_NAME_BYTES;
}

static evreplay_rc plan_result(evplan_rc result) {
    if (result == EVPLAN_OK) return EVREPLAY_SAME;
    if (result == EVPLAN_ARG) return EVREPLAY_ARG;
    return result == EVPLAN_MEMORY ? EVREPLAY_MEMORY : EVREPLAY_WIRING;
}

static evreplay_rc build_plan(evreplay *replay) {
    evplan_args args = {replay->config.application, EVWIRE_STRICT, replay->config.tables};
    return plan_result(evplan_build(&replay->plan, &args, &replay->report.wiring));
}

static evreplay_rc reuse_plan(evreplay *replay) {
    for (uint16_t system = 0; system < evplan_system_count(&replay->plan); system++) {
        evplan_clear_states(&replay->plan, system);
    }
    replay->report.wiring = replay->planned_wiring;
    return EVREPLAY_SAME;
}

evreplay_rc evreplay_plan(evreplay *replay, const ev_application *application, evplan_tables tables,
                          evwire_report *wiring) {
    evplan_args args = {application, EVWIRE_STRICT, tables};
    evreplay_rc result;
    if (replay == NULL) return EVREPLAY_ARG;
    memset(replay, 0, sizeof *replay);
    result = plan_result(evplan_build(&replay->plan, &args, &replay->planned_wiring));
    replay->planned = result == EVREPLAY_SAME ? EVREPLAY_PLANNED : 0;
    if (wiring != NULL) *wiring = replay->planned_wiring;
    return result;
}

static bool tables_same(const evplan_tables *left, const evplan_tables *right) {
    if (left->kinds != right->kinds || left->kind_cap != right->kind_cap) return false;
    if (left->refs != right->refs || left->ref_cap != right->ref_cap) return false;
    return left->instances == right->instances && left->instance_cap == right->instance_cap;
}

static bool plan_kept(const evreplay *replay, const evreplay_config *config) {
    if (replay->planned != EVREPLAY_PLANNED || replay->plan.application != config->application) return false;
    return tables_same(&replay->plan.tables, &config->tables);
}

static evreplay_rc prepare(evreplay *replay) {
    const evreplay_config *config = &replay->config;
    size_t need = evreplay_memory_bytes(config);
    evreplay_rc result;
    evlink_args links;
    if (need == 0 || !config_holds(config)) return EVREPLAY_ARG;
    if (config->memory_bytes < need) return EVREPLAY_MEMORY;
    result = replay->planned == EVREPLAY_PLANNED ? reuse_plan(replay) : build_plan(replay);
    if (result != EVREPLAY_SAME) return result;
    replay->area = config->memory;
    replay->area_cap = (uint32_t)evreplay_slot_bytes(config->group_bytes);
    memset(replay->area, 0, replay->area_cap);
    links = (evlink_args){&replay->plan, &replay->file, evreplay_windows(replay), config->window_bytes,
                          !config->fold_only};
    return evlink_init(&replay->links, &links) ? EVREPLAY_SAME : EVREPLAY_ARG;
}

static rawfile_open_args open_args(evreplay *replay) {
    rawfile_open_args args;
    memset(&args, 0, sizeof args);
    args.files = replay->config.files;
    args.name = replay->config.file_name;
    args.guard = replay->config.guard;
    args.group_max = replay->config.group_bytes;
    args.read_only = true;
    args.buffer = evreplay_walk_buffer(replay);
    args.buffer_bytes = replay->area_cap;
    args.visit = evreplay_visit;
    args.context = replay;
    return args;
}

static evreplay_rc walk(evreplay *replay) {
    rawfile_open_args args = open_args(replay);
    rawfile_opened opened;
    rawfile_rc result;
    memset(&opened, 0, sizeof opened);
    result = rawfile_open(&replay->file, &args, &opened);
    if (result == RAWFILE_REFUSED) return replay->report.result;
    if (result != RAWFILE_OK) return evreplay_of_file(result);
    replay->report.torn_bytes = opened.torn_bytes;
    return evreplay_after_walk(replay);
}

static evreplay_rc finish(evreplay *replay, evreplay_rc result, evreplay_report *report) {
    replay->report.result = result;
    if (result == EVREPLAY_SAME) {
        replay->report.system = 0;
        replay->report.step_seq = 0;
        replay->report.offset = 0;
        replay->report.byte = 0;
    }
    rawfile_close(&replay->file);
    if (report != NULL) *report = replay->report;
    return result;
}

evreplay_rc evreplay_run(evreplay *replay, const evreplay_config *config, evreplay_report *report) {
    evreplay_rc result;
    uint16_t system;
    if (replay == NULL || config == NULL) {
        if (report != NULL) memset(report, 0, sizeof *report);
        if (report != NULL) report->result = EVREPLAY_ARG;
        return EVREPLAY_ARG;
    }
    memset(replay, 0, plan_kept(replay, config) ? offsetof(evreplay, plan) : sizeof *replay);
    replay->config = *config;
    for (system = 0; system < EV_MAX_SYSTEMS; system++) replay->next_seq[system] = 1;
    result = prepare(replay);
    if (result == EVREPLAY_SAME) result = walk(replay);
    return finish(replay, result, report);
}
