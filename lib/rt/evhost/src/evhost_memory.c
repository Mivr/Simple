#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evhost/src/evhost_internal.h"

uint64_t evhost_round8(uint64_t value) {
    return (value + EVHOST_ALIGN - 1u) / EVHOST_ALIGN * EVHOST_ALIGN;
}

uint64_t evhost_add(uint64_t left, uint64_t right) {
    return left > UINT64_MAX - right ? UINT64_MAX : left + right;
}

static bool block_holds(uint32_t block) {
    return block >= EVHOST_MIN_BLOCK && block <= EVHOST_MAX_BLOCK && (block & (block - 1u)) == 0;
}

static bool shape_holds(const evhost_config *config) {
    if (config->group_bytes < RAWFILE_MIN_GROUP_BYTES || config->group_bytes > RAWFILE_MAX_GROUP_BYTES) return false;
    if (config->window_bytes < RAWFILE_MIN_WINDOW_BYTES || config->window_bytes % EVHOST_ALIGN != 0) return false;
    if (!block_holds(config->block_bytes)) return false;
    if (config->group_steps == 0 || config->group_steps > EVHOST_MAX_GROUP_STEPS) return false;
    return config->refusal_limit != 0;
}

static bool application_holds(const ev_application *application) {
    evplan_counts counts;
    evwire_report report;
    evwire_args args = {.application = application, .mode = EVWIRE_BENCH};
    if (!evplan_need(application, &counts)) return false;
    return evwire_check(&args, &report) != EVWIRE_ARG;
}

static bool steps_fit(const ev_application *application, uint32_t group_bytes) {
    for (uint16_t system = 0; system < application->system_count; system++) {
        if (application->systems[system]->step_bytes > group_bytes) return false;
    }
    return true;
}

static bool marked(const evhost_config *config, uint16_t system) {
    for (uint16_t index = 0; index < config->wait_kind_count; index++) {
        if (config->wait_kinds[index].system == system) return true;
    }
    return false;
}

uint64_t evhost_drain_bytes(const evhost_config *config) {
    const ev_application *application;
    uint64_t bound = 0;
    if (config == NULL || config->application == NULL || !evhost_waits_listed(config)) return 0;
    application = config->application;
    for (uint16_t system = 0; system < application->system_count; system++) {
        const ev_system *declared = application->systems[system];
        uint64_t inputs = (uint64_t)declared->inbox_inputs + (marked(config, system) ? 1u : 0u);
        if (declared->input_count == 0) continue;
        bound = evhost_add(bound, inputs * declared->step_bytes);
    }
    return bound;
}

static uint64_t inbox_total(const ev_application *application) {
    uint64_t total = 0;
    for (uint16_t system = 0; system < application->system_count; system++) {
        total += evhost_round8(application->systems[system]->inbox_bytes);
    }
    return total;
}

size_t evhost_memory_bytes(const evhost_config *config) {
    const ev_application *application;
    uint64_t total;
    if (config == NULL || !shape_holds(config) || !application_holds(config->application)) return 0;
    application = config->application;
    if (!steps_fit(application, config->group_bytes)) return 0;
    if (config->reserve_bytes < evhost_drain_bytes(config)) return 0;
    total = (uint64_t)config->group_bytes + RAWFILE_COMMIT_BYTES;
    total += ((uint64_t)application->system_count + 1u) * config->window_bytes;
    total += inbox_total(application);
    return (size_t)total;
}

static uint32_t instances_scratch(const ev_instance *instances, uint16_t count, uint32_t largest) {
    for (uint16_t index = 0; index < count; index++) {
        uint32_t bytes = instances[index].module->scratch_bytes;
        if (bytes > largest) largest = bytes;
    }
    return largest;
}

uint32_t evhost_largest_scratch(const ev_application *application) {
    uint32_t largest = 0;
    for (uint16_t system = 0; system < application->system_count; system++) {
        const ev_system *declared = application->systems[system];
        for (uint16_t subsystem = 0; subsystem < declared->subsystem_count; subsystem++) {
            const ev_subsystem *part = &declared->subsystems[subsystem];
            largest = instances_scratch(part->instances, part->instance_count, largest);
        }
        largest = instances_scratch(declared->shared, declared->shared_count, largest);
    }
    return largest;
}

void evhost_marks(evhost *host) {
    const evhost_config *config = &host->config;
    const ev_application *application = config->application;
    uint64_t slack = (uint64_t)EVHOST_SLACK_BLOCKS * config->block_bytes;
    uint64_t cut = RAWFILE_CUT_HEAD_BYTES + (uint64_t)config->group_bytes + RAWFILE_COMMIT_BYTES + slack;
    uint64_t floor = cut + RAWFILE_FRAME_BYTES + RAWFILE_MAX_BODY_BYTES + RAWFILE_COMMIT_BYTES + slack;
    for (uint16_t system = 0; system < application->system_count; system++) {
        uint64_t step = (uint64_t)application->systems[system]->step_bytes + RAWFILE_COMMIT_BYTES + slack;
        floor = evhost_add(floor, step);
    }
    host->floor_bytes = floor;
    host->step_mark = evhost_add(floor, (uint64_t)config->group_bytes + RAWFILE_COMMIT_BYTES + slack);
    host->push_mark = evhost_add(host->step_mark, config->reserve_bytes);
}

static bool inboxes_place(evhost *host, unsigned char *bytes, uint64_t *offset) {
    uint16_t count = evplan_system_count(&host->plan);
    for (uint16_t system = 0; system < count; system++) {
        if (!evinbox_init(&host->inboxes[system], &host->plan, system, bytes + *offset)) return false;
        *offset += evhost_round8(host->config.application->systems[system]->inbox_bytes);
        host->next_seq[system] = 1;
    }
    return true;
}

bool evhost_layout(evhost *host) {
    unsigned char *bytes = host->config.memory.bytes;
    uint32_t window = host->config.window_bytes;
    uint64_t offset = (uint64_t)evplan_system_count(&host->plan) * window;
    evlink_args links = {.plan = &host->plan, .file = &host->file, .windows = bytes, .window_bytes = window};
    host->spare_window = bytes + offset;
    offset += window;
    if (!inboxes_place(host, bytes, &offset)) return false;
    host->area = bytes + offset;
    host->area_cap = host->config.group_bytes + RAWFILE_COMMIT_BYTES;
    memset(host->area, 0, host->area_cap);
    return evlink_init(&host->links, &links);
}
