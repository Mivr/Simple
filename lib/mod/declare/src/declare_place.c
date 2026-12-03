#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/declare/src/declare_glue.h"

static const uint16_t place_base[] = {0, DECLARE_PLACE_TOOLS, DECLARE_PLACE_FAMILIES, DECLARE_PLACE_ACTIONS,
                                      DECLARE_PLACE_SERVER, DECLARE_PLACE_ENDPOINTS};
static const uint16_t place_cap[] = {0, ENDPOINTS_TOOLS_MAX, ENDPOINTS_FAMILIES_MAX, ENDPOINTS_ACTIONS_MAX, 1,
                                     ENDPOINTS_ROWS_MAX};

uint32_t declare_cap_of(uint8_t row_kind) {
    if (row_kind < DECLARE_TOOL || row_kind > DECLARE_ENDPOINT) return 0;
    return place_cap[row_kind];
}

uint32_t declare_place_of(uint8_t row_kind, uint16_t row) {
    if (row_kind < DECLARE_TOOL || row_kind > DECLARE_ENDPOINT) return DECLARE_PLACES;
    if (row >= place_cap[row_kind]) return DECLARE_PLACES;
    return (uint32_t)place_base[row_kind] + row;
}

bool declare_own_valid(call_address own) {
    return own.system >= 1u && own.system <= CALL_SYSTEM_MAX && own.slot >= 1u && own.slot <= CALL_SLOT_MAX;
}

bool declare_mine(const declare_progress *progress, call_address address) {
    return declare_own_valid(progress->own) && address.system == progress->own.system && address.slot == progress->own.slot;
}

uint32_t declare_after(uint32_t left_s, uint32_t missed) {
    uint64_t passed = 1u + (uint64_t)missed;
    return (uint64_t)left_s > passed ? (uint32_t)((uint64_t)left_s - passed) : 0u;
}
