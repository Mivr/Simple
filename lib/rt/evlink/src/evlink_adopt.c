#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evlink/src/evlink_internal.h"

static void forget_targets(evlink *links) {
    uint16_t target;
    for (target = 0; target < EV_MAX_SYSTEMS; target++) links->targets[target].known = false;
}

static evlink_rc adopt_head(evlink_pass *pass) {
    evlink *links = pass->links;
    links->starts = pass->head.start;
    if (links->stepped_since_open) memcpy(links->prior, links->latest, sizeof links->prior);
    memset(links->latest, 0, sizeof links->latest);
    links->opened = true;
    links->stepped_since_open = false;
    links->opened_at = pass->record->offset;
    if (links->args.replay) {
        links->route_count = 0;
        return EVLINK_OK;
    }
    forget_targets(links);
    evlink_routes_forget(links);
    return EVLINK_OK;
}

static evlink_rc adopt_system(evlink_pass *pass, const evlink_listed *listed) {
    evlink *links = pass->links;
    evlink_target *target = &links->targets[listed->index];
    evlink_outlets *outlets = &links->latest[listed->index];
    uint16_t index;
    bool keep = links->args.replay && target->known && target->next > listed->position;
    if (!keep) target->next = listed->position;
    target->known = true;
    target->ready = false;
    outlets->count = listed->outlets;
    for (index = 0; index < listed->outlets; index++) {
        outlets->kinds[index] = evlink_load16(listed->outlet_bytes + (uint32_t)index * EVLINK_OUTLET_BYTES);
    }
    return EVLINK_OK;
}

static evlink_rc adopt_route(evlink_pass *pass, const evlink_route *route) {
    evlink *links = pass->links;
    if (!links->args.replay) {
        evlink_route_match(links, route);
        return EVLINK_OK;
    }
    if (links->route_count >= EV_MAX_ROUTES) return EVLINK_CORRUPT;
    links->routes[links->route_count] = *route;
    links->route_count++;
    return EVLINK_OK;
}

evlink_rc evlink_open_apply(evlink *links, const rawfile_record *record) {
    evlink_pass pass = {links, record, adopt_head, adopt_system, adopt_route, {0, 0, 0}, 0, 0};
    evlink_rc result = evlink_open_check(links, record);
    if (result == EVLINK_OK && links->args.replay) result = evlink_open_skips(links, record);
    if (result != EVLINK_OK) return result;
    return evlink_open_walk(&pass);
}
