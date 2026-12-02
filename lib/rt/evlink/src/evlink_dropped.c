#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evlink/src/evlink_internal.h"

static void cursors_forget(evlink *links) {
    uint16_t target;
    for (target = 0; target < EV_MAX_SYSTEMS; target++) {
        memset(&links->targets[target].cursor, 0, sizeof links->targets[target].cursor);
    }
}

void evlink_dropped_reset(evlink *links) {
    links->dropped_offset = 0;
    links->dropped_route = 0;
    links->dropped = false;
    memset(links->dropped_reserved, 0, sizeof links->dropped_reserved);
}

bool evlink_dropped_at(const evlink *links, uint16_t *route, uint64_t *offset) {
    if (links == NULL || route == NULL || offset == NULL || !links->dropped) return false;
    *route = links->dropped_route;
    *offset = links->dropped_offset;
    return true;
}

static bool carries(const rawfile_record *record, const evlink_route *route) {
    if (record->type != RAWFILE_EVENT || record->head.kind != route->from_kind) return false;
    return (uint32_t)record->system == (uint32_t)route->from + 1u;
}

static evlink_rc look(const evlink *links, const evlink_route *route, uint64_t start, uint64_t *found) {
    uint16_t slot = route->into != 0 ? route->into : route->from;
    unsigned char *window = links->args.windows + (uint64_t)slot * links->args.window_bytes;
    rawfile_cursor cursor;
    rawfile_record record;
    rawfile_rc result;
    if (!rawfile_cursor_init(&cursor, window, links->args.window_bytes, start)) return EVLINK_ARG;
    for (;;) {
        result = rawfile_next(links->args.file, &cursor, &record);
        if (result == RAWFILE_END) return EVLINK_OK;
        if (result != RAWFILE_OK) return evlink_file_rc(result);
        if (carries(&record, route)) {
            *found = record.offset;
            return EVLINK_DROPPED;
        }
    }
}

static evlink_rc check_removed(evlink_pass *pass, const evlink_route *route) {
    evlink *links = pass->links;
    uint16_t total = evlink_system_total(links);
    uint64_t start;
    uint64_t found = 0;
    evlink_rc result;
    if (route->from >= total || route->into >= total) return EVLINK_CORRUPT;
    if (evlink_build_has(links, route)) return EVLINK_OK;
    start = links->targets[route->into].next;
    if (route->since > start) start = route->since;
    result = look(links, route, start, &found);
    if (result == EVLINK_DROPPED) {
        links->dropped_route = pass->route_index;
        links->dropped_offset = found;
        links->dropped = true;
    }
    return result;
}

static evlink_rc walk_last_open(evlink *links) {
    rawfile_cursor cursor;
    rawfile_record open;
    rawfile_rc read;
    evlink_pass pass;
    if (!rawfile_cursor_init(&cursor, links->args.windows, links->args.window_bytes, links->opened_at)) {
        return EVLINK_ARG;
    }
    read = rawfile_next(links->args.file, &cursor, &open);
    if (read != RAWFILE_OK) return evlink_file_rc(read);
    if (open.type != RAWFILE_OPEN || open.offset != links->opened_at) return EVLINK_CORRUPT;
    pass = (evlink_pass){links, &open, NULL, NULL, check_removed, {0, 0, 0}, 0, 0};
    return evlink_open_walk(&pass);
}

evlink_rc evlink_routes_dropped(evlink *links) {
    evlink_rc result = EVLINK_OK;
    if (links->opened && links->opened_at < rawfile_synced_end(links->args.file)) result = walk_last_open(links);
    cursors_forget(links);
    return result;
}
