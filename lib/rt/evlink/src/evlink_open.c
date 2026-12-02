#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evlink/src/evlink_internal.h"

static evlink_rc read_head(evlink_reader *reader, evlink_open_head *head) {
    head->systems = evlink_read16(reader);
    head->routes = evlink_read16(reader);
    evlink_read_zero(reader, EVLINK_HEAD_ZERO_BYTES);
    head->start = evlink_read64(reader);
    if (reader->broken || head->systems > EV_MAX_SYSTEMS || head->routes > EV_MAX_ROUTES) return EVLINK_CORRUPT;
    return EVLINK_OK;
}

static evlink_rc read_system(evlink_reader *reader, evlink_listed *listed) {
    uint32_t outlet_bytes;
    listed->name = evlink_read_bytes(reader, EVLINK_NAME_BYTES);
    listed->position = evlink_read64(reader);
    listed->catalogs = evlink_read16(reader);
    listed->outlets = evlink_read16(reader);
    evlink_read_zero(reader, EVLINK_SYSTEM_ZERO_BYTES);
    if (reader->broken || listed->catalogs > EV_SCOPE_COUNT || listed->outlets > EV_MAX_OUTLETS) return EVLINK_CORRUPT;
    outlet_bytes = (uint32_t)listed->outlets * EVLINK_OUTLET_BYTES;
    listed->catalog_bytes = evlink_read_bytes(reader, (uint32_t)listed->catalogs * EVLINK_CATALOG_BYTES);
    listed->outlet_bytes = evlink_read_bytes(reader, outlet_bytes);
    evlink_read_zero(reader, (uint32_t)(evlink_round8(outlet_bytes) - outlet_bytes));
    return reader->broken ? EVLINK_CORRUPT : EVLINK_OK;
}

static evlink_rc read_route(evlink_reader *reader, uint16_t systems, evlink_route *route) {
    uint16_t from = evlink_read16(reader);
    uint16_t into;
    route->from_kind = evlink_read16(reader);
    into = evlink_read16(reader);
    route->into_kind = evlink_read16(reader);
    route->since = evlink_read64(reader);
    route->known = true;
    if (reader->broken || from == 0 || into == 0 || from > systems || into > systems || from == into) {
        return EVLINK_CORRUPT;
    }
    route->from = (uint16_t)(from - 1u);
    route->into = (uint16_t)(into - 1u);
    return EVLINK_OK;
}

static evlink_rc walk_systems(evlink_pass *pass, evlink_reader *reader) {
    evlink_listed listed;
    evlink_rc result = EVLINK_OK;
    uint16_t index;
    for (index = 0; result == EVLINK_OK && index < pass->head.systems; index++) {
        listed.index = index;
        result = read_system(reader, &listed);
        if (result == EVLINK_OK && pass->system_rule != NULL) result = pass->system_rule(pass, &listed);
    }
    return result;
}

static evlink_rc walk_routes(evlink_pass *pass, evlink_reader *reader) {
    evlink_route route;
    evlink_rc result = EVLINK_OK;
    uint16_t index;
    for (index = 0; result == EVLINK_OK && index < pass->head.routes; index++) {
        pass->route_index = index;
        result = read_route(reader, pass->head.systems, &route);
        if (result == EVLINK_OK && pass->route_rule != NULL) result = pass->route_rule(pass, &route);
    }
    return result;
}

evlink_rc evlink_open_walk(evlink_pass *pass) {
    evlink_reader reader = evlink_reader_of(pass->record->body, pass->record->body_bytes);
    evlink_rc result = read_head(&reader, &pass->head);
    if (result == EVLINK_OK && pass->head_rule != NULL) result = pass->head_rule(pass);
    if (result == EVLINK_OK) result = walk_systems(pass, &reader);
    if (result == EVLINK_OK) result = walk_routes(pass, &reader);
    if (result == EVLINK_OK && !evlink_read_done(&reader)) result = EVLINK_CORRUPT;
    return result;
}

static bool offset_fits(const evlink_pass *pass, uint64_t offset) {
    if (offset % EVLINK_ALIGN != 0) return false;
    return offset >= evlink_floor(pass->links) && offset <= pass->record->group;
}

static uint16_t listed_before(const evlink *links) {
    uint16_t count = 0;
    uint16_t target;
    for (target = 0; target < EV_MAX_SYSTEMS; target++) {
        if (links->targets[target].known) count++;
    }
    return count;
}

static evlink_rc check_head(evlink_pass *pass) {
    if (pass->head.systems > evlink_system_total(pass->links) || pass->head.systems < pass->previous) {
        return EVLINK_SYSTEMS;
    }
    return pass->head.start == pass->links->starts + 1u ? EVLINK_OK : EVLINK_CORRUPT;
}

static evlink_rc check_system(evlink_pass *pass, const evlink_listed *listed) {
    const ev_system *system = evlink_system_decl(pass->links, listed->index);
    evlink_rc result;
    if (system == NULL) return EVLINK_SYSTEMS;
    result = evlink_check_name(system, listed->name);
    if (result == EVLINK_OK && !offset_fits(pass, listed->position)) result = EVLINK_CORRUPT;
    if (result == EVLINK_OK) result = evlink_check_catalogs(system, listed);
    return result;
}

static evlink_rc check_route(evlink_pass *pass, const evlink_route *route) {
    return offset_fits(pass, route->since) ? EVLINK_OK : EVLINK_CORRUPT;
}

evlink_rc evlink_open_check(evlink *links, const rawfile_record *record) {
    evlink_pass pass = {links, record, check_head, check_system, check_route, {0, 0, 0}, listed_before(links), 0};
    return evlink_open_walk(&pass);
}

static evlink_rc skip_system(evlink_pass *pass, const evlink_listed *listed) {
    const evlink_target *target = &pass->links->targets[listed->index];
    if (!target->known || listed->position <= target->next) return EVLINK_OK;
    return evlink_model_skips(pass->links, listed->index, listed->position);
}

evlink_rc evlink_open_skips(evlink *links, const rawfile_record *record) {
    evlink_pass pass = {links, record, NULL, skip_system, NULL, {0, 0, 0}, 0, 0};
    return evlink_open_walk(&pass);
}
