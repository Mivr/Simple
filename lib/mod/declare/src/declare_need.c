#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/declare/src/declare_glue.h"

static const uint8_t need_order[] = {DECLARE_ENDPOINT, DECLARE_SERVER, DECLARE_TOOL, DECLARE_FAMILY, DECLARE_ACTION};

uint32_t declare_wait_need(const declare_wait *wait) {
    if (wait->current == 0u || wait->fresh != 0u) return 1;
    if (wait->seen != 0u) return 0;
    if (wait->refused != 0u || wait->left_s == 0u) return 1;
    return wait->left_s;
}

static declare_wait folded(const declare_need_scan *scan, const declare_wait *wait) {
    declare_wait copy = *wait;
    if (scan->fold == DECLARE_FOLD_TICK) declare_wait_tick(&copy, scan->missed);
    if (scan->fold == DECLARE_FOLD_START) declare_wait_restart(&copy);
    return copy;
}

static uint32_t accepted_need(const declare_need_scan *scan, declare_ref ref, const declare_wait *wait) {
    unsigned char hash[DECLARE_HASH_BYTES];
    uint32_t bytes = 0;
    if (scan->hashes_checked) return 0;
    bytes = declare_wire_write(scan->table, ref, scan->wire, DECLARE_WIRE_MAX);
    if (bytes == 0u) return 0;
    declare_wire_hash(scan->wire, bytes, hash);
    return memcmp(hash, wait->hash, DECLARE_HASH_BYTES) == 0 ? 0u : 1u;
}

static uint32_t row_need(const declare_need_scan *scan, declare_ref ref) {
    declare_wait wait = folded(scan, &scan->progress->rows[declare_place_of(ref.row_kind, ref.row)]);
    uint32_t need = 0;
    if (wait.fresh != 0u) return 1;
    if (wait.accepted != 0u) return accepted_need(scan, ref, &wait);
    need = declare_wait_need(&wait);
    if (need == 0u) return 0;
    return declare_wire_write(scan->table, ref, scan->wire, DECLARE_WIRE_MAX) == 0u ? 0u : need;
}

static uint32_t least_of(uint32_t least, uint32_t need) {
    if (need == 0u) return least;
    return least == 0u || need < least ? need : least;
}

static uint32_t kind_need(const declare_need_scan *scan, uint8_t row_kind, uint32_t least) {
    uint32_t count = declare_rows_of(scan->table, row_kind);
    uint32_t found = least;
    for (uint16_t row = 0; row < count && found != 1u; row++) {
        found = least_of(found, row_need(scan, (declare_ref){.row_kind = row_kind, .reserved = 0, .row = row}));
    }
    return found;
}

uint32_t declare_need(const declare_need_scan *scan) {
    uint32_t least = 0;
    if (!declare_own_valid(scan->progress->own)) return 0;
    for (uint32_t nth = 0; nth < sizeof need_order && least != 1u; nth++) {
        least = kind_need(scan, need_order[nth], least);
    }
    return least;
}
