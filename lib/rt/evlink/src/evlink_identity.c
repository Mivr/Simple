#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evlink/src/evlink_internal.h"

evlink_rc evlink_check_name(const ev_system *system, const unsigned char *stored) {
    unsigned char expected[EVLINK_NAME_BYTES];
    evlink_name_field(system->name, expected);
    return memcmp(expected, stored, EVLINK_NAME_BYTES) == 0 ? EVLINK_OK : EVLINK_SYSTEMS;
}

static evlink_rc check_catalog(const ev_system *system, uint16_t scope, uint32_t entries, const unsigned char *stored) {
    const ev_catalog *catalog = evlink_catalog_of(system, scope);
    uint8_t head[EVCAT_HASH_BYTES];
    if (catalog == NULL || entries > catalog->entry_count || entries > EV_MAX_ENTRIES) return EVLINK_CATALOG;
    if (!evcat_head(catalog, (uint16_t)entries, head)) return EVLINK_CATALOG;
    return memcmp(head, stored, EVCAT_HASH_BYTES) == 0 ? EVLINK_OK : EVLINK_CATALOG;
}

evlink_rc evlink_check_catalogs(const ev_system *system, const evlink_listed *listed) {
    uint32_t lowest = 0;
    uint16_t index;
    for (index = 0; index < listed->catalogs; index++) {
        const unsigned char *bytes = listed->catalog_bytes + (uint32_t)index * EVLINK_CATALOG_BYTES;
        uint16_t scope = evlink_load16(bytes);
        evlink_rc result;
        if (scope < lowest || scope >= EV_SCOPE_COUNT || evlink_load16(bytes + 2) != 0) return EVLINK_CORRUPT;
        lowest = (uint32_t)scope + 1u;
        result = check_catalog(system, scope, evlink_load32(bytes + 4), bytes + EVLINK_CATALOG_HEAD_AT);
        if (result != EVLINK_OK) return result;
    }
    return EVLINK_OK;
}
