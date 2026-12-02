#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evlink/src/evlink_internal.h"

static uint64_t outlet_bytes(uint16_t outlets) {
    return evlink_round8((uint64_t)outlets * EVLINK_OUTLET_BYTES);
}

static uint64_t system_bytes(const ev_system *system) {
    uint64_t catalogs = (uint64_t)evlink_catalog_count(system) * EVLINK_CATALOG_BYTES;
    return EVLINK_SYSTEM_HEAD_BYTES + catalogs + outlet_bytes(evlink_outlet_count(system));
}

static uint64_t body_size(const evlink *links) {
    uint64_t size = EVLINK_BODY_HEAD_BYTES + (uint64_t)links->route_count * EVLINK_ROUTE_BYTES;
    uint16_t system;
    for (system = 0; system < evlink_system_total(links); system++) {
        const ev_system *decl = evlink_system_decl(links, system);
        if (decl == NULL) return UINT64_MAX;
        size += system_bytes(decl);
    }
    return size;
}

static void put_catalog(evlink_writer *writer, const ev_catalog *catalog, uint16_t scope) {
    uint8_t head[EVCAT_HASH_BYTES] = {0};
    if (!evcat_head(catalog, catalog->entry_count, head)) writer->cap = 0;
    evlink_put16(writer, scope);
    evlink_put_zero(writer, 2);
    evlink_put32(writer, catalog->entry_count);
    evlink_put_bytes(writer, head, EVCAT_HASH_BYTES);
}

static void put_outlets(evlink_writer *writer, const ev_system *system) {
    uint16_t outlets = evlink_outlet_count(system);
    uint16_t index;
    for (index = 0; index < outlets; index++) evlink_put16(writer, system->outlets[index].kind);
    evlink_put_zero(writer, (uint32_t)(outlet_bytes(outlets) - (uint64_t)outlets * EVLINK_OUTLET_BYTES));
}

static void put_system(evlink_writer *writer, const evlink *links, uint16_t system) {
    const ev_system *decl = evlink_system_decl(links, system);
    unsigned char name[EVLINK_NAME_BYTES];
    uint16_t scope;
    evlink_name_field(decl->name, name);
    evlink_put_bytes(writer, name, EVLINK_NAME_BYTES);
    evlink_put64(writer, links->targets[system].next);
    evlink_put16(writer, evlink_catalog_count(decl));
    evlink_put16(writer, evlink_outlet_count(decl));
    evlink_put_zero(writer, EVLINK_SYSTEM_ZERO_BYTES);
    for (scope = 0; scope < EV_SCOPE_COUNT; scope++) {
        const ev_catalog *catalog = evlink_catalog_of(decl, scope);
        if (catalog != NULL) put_catalog(writer, catalog, scope);
    }
    put_outlets(writer, decl);
}

static void put_route(evlink_writer *writer, const evlink_route *route) {
    evlink_put16(writer, (uint16_t)(route->from + 1u));
    evlink_put16(writer, route->from_kind);
    evlink_put16(writer, (uint16_t)(route->into + 1u));
    evlink_put16(writer, route->into_kind);
    evlink_put64(writer, route->since);
}

uint32_t evlink_body(const evlink *links, unsigned char *body, uint32_t cap) {
    evlink_writer writer = {body, cap, 0};
    uint64_t size;
    uint16_t index;
    if (links == NULL || body == NULL) return 0;
    size = body_size(links);
    if (size > cap || size > RAWFILE_MAX_BODY_BYTES) return 0;
    evlink_put16(&writer, evlink_system_total(links));
    evlink_put16(&writer, links->route_count);
    evlink_put_zero(&writer, EVLINK_HEAD_ZERO_BYTES);
    evlink_put64(&writer, links->starts);
    for (index = 0; index < evlink_system_total(links); index++) put_system(&writer, links, index);
    for (index = 0; index < links->route_count; index++) put_route(&writer, &links->routes[index]);
    return writer.position == size ? (uint32_t)size : 0;
}
