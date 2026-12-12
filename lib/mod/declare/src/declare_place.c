#include <stdbool.h>
#include <stddef.h>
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

uint32_t declare_rows_of(const declare_table *table, uint8_t row_kind) {
    const uint32_t counts[] = {0,
                               table->tools != NULL ? table->tool_count : 0u,
                               table->families != NULL ? table->family_count : 0u,
                               table->actions != NULL ? table->action_count : 0u,
                               table->server != NULL ? 1u : 0u,
                               table->endpoints != NULL ? table->endpoint_count : 0u};
    uint32_t cap = declare_cap_of(row_kind);
    if (row_kind < DECLARE_TOOL || row_kind > DECLARE_ENDPOINT) return 0;
    return counts[row_kind] < cap ? counts[row_kind] : cap;
}

void declare_wait_tick(declare_wait *wait, uint32_t missed) {
    if (wait->current != 1u) return;
    if (wait->fresh != 0u) wait->fresh = 0;
    else wait->left_s = declare_after(wait->left_s, missed);
}

void declare_wait_restart(declare_wait *wait) {
    wait->current = 0;
    wait->fresh = 0;
    wait->refused = 0;
    wait->seen = 0;
    wait->left_s = 0;
    wait->seq = 0;
}

bool declare_refusal_hits(const declare_wait *wait, uint64_t origin_seq) {
    return wait->current == 1u && wait->seen == 0u && wait->seq == origin_seq;
}
