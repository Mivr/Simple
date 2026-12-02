#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evlink/src/evlink_internal.h"

bool evlink_init(evlink *links, const evlink_args *args) {
    if (links == NULL || args == NULL || args->plan == NULL || args->file == NULL) return false;
    if (!evlink_aligned(args->windows) || args->window_bytes % EVLINK_ALIGN != 0) return false;
    if (args->window_bytes < RAWFILE_MIN_WINDOW_BYTES) return false;
    memset(links, 0, sizeof *links);
    links->args = *args;
    if (!args->replay) evlink_routes_from_build(links);
    return true;
}

static bool in_range(const evlink *links) {
    return links->import_state == EVLINK_IMPORT_BEGUN;
}

static void mark_step(evlink *links, const rawfile_record *record) {
    links->last_step_group = record->group;
    links->stepped_since_open = true;
}

static evlink_rc apply_received(evlink *links, const rawfile_record *record) {
    uint16_t target = (uint16_t)(record->system - 1u);
    evlink_rc result;
    if (in_range(links)) return EVLINK_OK;
    if (record->system == 0 || target >= evlink_system_total(links)) return EVLINK_SYSTEMS;
    if (links->args.replay) result = evlink_model_received(links, record, target);
    else result = evlink_recover_received(links, record, target);
    if (result == EVLINK_OK) mark_step(links, record);
    return result;
}

evlink_rc evlink_apply(evlink *links, const rawfile_record *record) {
    if (links == NULL || record == NULL) return EVLINK_ARG;
    if (evlink_inside_ended_group(links, record)) return EVLINK_ORDER;
    if (record->type == RAWFILE_OPEN) return evlink_open_apply(links, record);
    if (record->type == RAWFILE_IMPORT) return evlink_import_apply(links, record);
    if (record->type == RAWFILE_RECEIVED) return apply_received(links, record);
    if (record->type == RAWFILE_EVENT && !in_range(links)) mark_step(links, record);
    return EVLINK_OK;
}

evlink_rc evlink_begin(evlink *links) {
    uint64_t end;
    evlink_rc result;
    if (links == NULL || links->args.replay) return EVLINK_ARG;
    evlink_dropped_reset(links);
    if (links->import_state == EVLINK_IMPORT_BEGUN) return EVLINK_IMPORT;
    result = evlink_routes_dropped(links);
    if (result != EVLINK_OK) return result;
    end = rawfile_synced_end(links->args.file);
    result = evlink_routes_place(links, end);
    if (result != EVLINK_OK) return result;
    evlink_targets_place(links, end);
    links->starts++;
    return EVLINK_OK;
}

uint64_t evlink_starts(const evlink *links) {
    return links == NULL ? 0 : links->starts;
}

uint64_t evlink_import_end(const evlink *links) {
    return links == NULL ? 0 : links->import_end;
}

uint64_t evlink_last_step_group(const evlink *links) {
    return links == NULL ? 0 : links->last_step_group;
}

static bool listed(const evlink_outlets *outlets, uint16_t kind) {
    uint16_t index;
    for (index = 0; index < outlets->count && index < EV_MAX_OUTLETS; index++) {
        if (outlets->kinds[index] == kind) return true;
    }
    return false;
}

bool evlink_prior_outlet(const evlink *links, uint16_t system, uint16_t kind) {
    const evlink_outlets *in_force;
    if (links == NULL || !links->opened || links->last_step_group == 0 || system >= EV_MAX_SYSTEMS) return false;
    if (kind == EV_KIND_STEP_REFUSED) return true;
    in_force = links->stepped_since_open ? &links->latest[system] : &links->prior[system];
    return listed(in_force, kind);
}
