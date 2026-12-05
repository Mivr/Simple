#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evhost/src/evhost_internal.h"

evhost_rc evhost_write_open_group(evhost *host, evhost_report *report) {
    uint32_t body = evlink_body(&host->links, host->spare_window, host->config.window_bytes);
    ev_bytes bytes = {.bytes = host->spare_window, .len = body, .reserved = 0};
    uint32_t size;
    rawfile_rc committed;
    if (body == 0) return EVHOST_LINKS;
    size = rawfile_put_body(host->area, host->group_limit, RAWFILE_OPEN, bytes);
    if (size == 0) return EVHOST_LINKS;
    committed = rawfile_commit(&host->file, host->area, size, host->area_cap);
    memset(host->area, 0, (size_t)size + RAWFILE_COMMIT_BYTES);
    report->file = committed;
    if (committed != RAWFILE_OK) return evhost_file_failure(committed);
    host->open = true;
    return EVHOST_OK;
}

static bool redeliverable(const evhost *host, const rawfile_record *record) {
    uint16_t system = (uint16_t)(record->system - 1u);
    if (!evhost_is_outlet(host, record)) return false;
    return evlink_prior_outlet(&host->links, system, record->head.kind);
}

static evhost_rc read_failure(rawfile_rc result) {
    return result == RAWFILE_CORRUPT ? EVHOST_CORRUPT : EVHOST_IO;
}

evhost_rc evhost_redeliver(evhost *host, uint64_t *count) {
    uint64_t group_at = evlink_last_step_group(&host->links);
    rawfile_cursor cursor;
    rawfile_record record;
    rawfile_rc result = RAWFILE_OK;
    if (group_at == 0) return EVHOST_OK;
    if (!rawfile_cursor_init(&cursor, host->spare_window, host->config.window_bytes, group_at)) return EVHOST_IO;
    while (result == RAWFILE_OK) {
        result = rawfile_next(&host->file, &cursor, &record);
        if (result != RAWFILE_OK || record.group != group_at) break;
        if (!redeliverable(host, &record)) continue;
        if (!evhost_deliver_record(host, &record, true)) return EVHOST_OUTLET;
        *count += 1;
    }
    return result == RAWFILE_OK || result == RAWFILE_END ? EVHOST_OK : read_failure(result);
}

static evhost_rc flush(evhost_group *group) {
    evhost_rc result = evhost_group_finish(group);
    evhost_group_start(group, group->host);
    return result;
}

static evhost_rc started_step(evhost_group *group, uint16_t system) {
    evhost *host = group->host;
    uint64_t starts = evlink_starts(&host->links);
    _Alignas(EVHOST_ALIGN) unsigned char payload[EVHOST_STARTED_BYTES];
    evstep_input input = {.system = system, .stored = false, .origin = NULL, .payload = payload};
    evhost_rc result = EVHOST_OK;
    memcpy(payload, &starts, sizeof payload);
    if (!evhost_group_fits(group, system, EV_KIND_STARTED, false)) result = flush(group);
    if (result != EVHOST_OK) return result;
    input.head = (ev_head){.len = EVHOST_STARTED_BYTES, .kind = EV_KIND_STARTED, .reserved = 0,
                           .seq = host->next_seq[system], .cause = 0, .time_us = evhost_wall_stamp(host)};
    result = evhost_group_step(group, &input, EVHOST_DAMAGED);
    if (result != EVHOST_OK) return result;
    if (group->refused_system != EVHOST_NONE || group->steps >= host->config.group_steps) return flush(group);
    return EVHOST_OK;
}

evhost_rc evhost_start_group(evhost *host) {
    evhost_group group;
    uint16_t count = evplan_system_count(&host->plan);
    evhost_group_start(&group, host);
    for (uint16_t system = 0; system < count; system++) {
        evhost_rc result = started_step(&group, system);
        if (result != EVHOST_OK) return result;
    }
    return evhost_group_finish(&group);
}
