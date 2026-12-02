#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evhost/src/evhost_internal.h"

bool evhost_is_outlet(const evhost *host, const rawfile_record *record) {
    const evplan_kind *kind;
    if (record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED) return false;
    if (record->system == 0) return false;
    kind = evplan_kind_of(&host->plan, (uint16_t)(record->system - 1u), record->head.kind);
    return kind != NULL && (kind->flags & EVPLAN_OUTLET) != 0;
}

bool evhost_deliver_record(evhost *host, const rawfile_record *record, bool again) {
    evhost_delivery delivery = {.system = (uint16_t)(record->system - 1u), .again = again, .head = record->head,
                                .payload = record->payload};
    const evhost_outlet *outlet = &host->config.outlet;
    bool taken;
    host->delivering = true;
    taken = outlet->deliver(outlet->context, &delivery);
    host->delivering = false;
    return taken;
}

static evhost_rc fold_record(evhost *host, uint16_t system, const rawfile_record *record) {
    const evplan_kind *kind;
    ev_head head = record->head;
    if (record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED) return EVHOST_OK;
    if (record->system != (uint32_t)system + 1u) return EVHOST_OK;
    kind = evplan_kind_of(&host->plan, system, record->head.kind);
    if (kind == NULL || kind->entry == NULL) return EVHOST_CORRUPT;
    if (evcat_layout(kind->entry, record->payload, record->head.len) != EVCAT_VALID) return EVHOST_CORRUPT;
    evstep_fold(&host->plan, system, &head, record->payload);
    return EVHOST_OK;
}

evhost_rc evhost_refold(evhost *host, uint16_t system) {
    rawfile_cursor cursor;
    rawfile_record record;
    evhost_rc result = EVHOST_OK;
    evplan_clear_states(&host->plan, system);
    if (!rawfile_cursor_init(&cursor, host->spare_window, host->config.window_bytes, RAWFILE_HEADER_BYTES)) {
        return EVHOST_IO;
    }
    while (result == EVHOST_OK) {
        rawfile_rc read = rawfile_next(&host->file, &cursor, &record);
        if (read == RAWFILE_END) return EVHOST_OK;
        if (read != RAWFILE_OK) return read == RAWFILE_CORRUPT ? EVHOST_CORRUPT : EVHOST_IO;
        result = fold_record(host, system, &record);
    }
    return result;
}

static evhost_rc deliver_group(evhost_group *group) {
    evhost *host = group->host;
    uint32_t position = 0;
    rawfile_record record;
    while (position < group->area.used) {
        uint32_t left = group->area.used - position;
        if (!rawfile_parse(host->area + position, left, group->base + position, &record)) return EVHOST_DAMAGED;
        position += record.size;
        if (!evhost_is_outlet(host, &record)) continue;
        if (!evhost_deliver_record(host, &record, false)) return EVHOST_OUTLET;
        group->outlets++;
    }
    return EVHOST_OK;
}

static evhost_rc commit_group(evhost_group *group) {
    evhost *host = group->host;
    uint32_t digest = 0;
    rawfile_rc result;
    if (host->config.check_states) {
        bool walked = evhost_trail(host->area, 0, group->area.used, &digest);
        if (!walked || digest != group->trail) return EVHOST_DAMAGED;
    }
    result = rawfile_commit(&host->file, host->area, group->area.used, host->area_cap);
    return evhost_file_failure(result);
}

static evhost_rc count_refusals(evhost *host, uint32_t refused) {
    uint32_t total = (uint32_t)host->refusals + refused;
    host->refusals = total > UINT16_MAX ? UINT16_MAX : (uint16_t)total;
    return host->refusals >= host->config.refusal_limit ? EVHOST_REFUSALS : EVHOST_OK;
}

evhost_rc evhost_group_finish(evhost_group *group) {
    evhost *host = group->host;
    evhost_rc result;
    if (group->steps == 0) return EVHOST_OK;
    result = commit_group(group);
    if (result == EVHOST_OK && group->refused_system != EVHOST_NONE) result = evhost_refold(host, group->refused_system);
    if (result == EVHOST_OK) result = deliver_group(group);
    memset(host->area, 0, (size_t)group->area.used + RAWFILE_COMMIT_BYTES);
    if (result == EVHOST_OK) result = count_refusals(host, group->refused);
    if (result != EVHOST_OK) evhost_shut(host);
    return result;
}
