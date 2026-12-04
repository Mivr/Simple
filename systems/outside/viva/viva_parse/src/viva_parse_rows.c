#include <string.h>

#include "systems/outside/viva/viva_parse/src/viva_parse_part.h"

void viva_parse_count_row(viva_parse_walker *walker) {
    if (walker->done.rows < UINT32_MAX) walker->done.rows++;
}

void viva_parse_count_skip(viva_parse_walker *walker) {
    if (walker->done.skipped < UINT32_MAX) walker->done.skipped++;
}

void viva_parse_count_put(viva_parse_walker *walker, uint32_t puts) {
    walker->done.put = walker->done.put > UINT32_MAX - puts ? UINT32_MAX : walker->done.put + puts;
}

bool viva_parse_emitted(viva_parse_walker *walker, bool emitted) {
    if (!emitted) walker->failed = true;
    return emitted;
}

static int field_of(viva_parse_walker *walker, const viva_parse_rows *rows, uint8_t key, jpull_kind_t kind) {
    if (key >= rows->key_count) return VIVA_PARSE_TAKE_SKIP;
    return rows->field(walker, key, kind);
}

bool viva_parse_object(viva_parse_walker *walker, const viva_parse_rows *rows, bool *repeated) {
    uint32_t seen = 0;
    for (;;) {
        jpull_kind_t kind = viva_parse_next_token(&walker->reader);
        uint8_t key;
        int take;
        if (kind == JP_END_OBJ) return true;
        if (kind != JP_KEY) return false;
        key = viva_parse_key_index(&walker->reader.tok, rows->keys, rows->key_count);
        if (key < rows->key_count && (seen & (1u << key)) != 0) *repeated = true;
        if (key < rows->key_count) seen |= 1u << key;
        kind = viva_parse_next_token(&walker->reader);
        take = field_of(walker, rows, key, kind);
        if (take == VIVA_PARSE_TAKE_FAIL) return false;
        if (take == VIVA_PARSE_TAKE_SKIP && !viva_parse_skip(&walker->reader, kind)) return false;
    }
}

static bool element(viva_parse_walker *walker, const viva_parse_rows *rows, jpull_kind_t kind) {
    bool repeated = false;
    viva_parse_count_row(walker);
    if (kind != JP_BEGIN_OBJ) {
        viva_parse_count_skip(walker);
        return viva_parse_skip(&walker->reader, kind);
    }
    rows->row_start(walker);
    if (!viva_parse_object(walker, rows, &repeated)) return false;
    rows->row_end(walker, repeated);
    return true;
}

static bool element_start(jpull_kind_t kind) {
    return kind != JP_ERROR && kind != JP_END && kind != JP_END_OBJ && kind != JP_KEY;
}

int viva_parse_rows_read(viva_parse_walker *walker, const viva_parse_rows *rows) {
    for (uint32_t count = 0;; count++) {
        jpull_kind_t kind = viva_parse_next_token(&walker->reader);
        if (kind == JP_END_ARR) return VIVA_PARSE_ENDED;
        if (!element_start(kind)) return VIVA_PARSE_BROKEN;
        if (count >= walker->limit) {
            walker->pause_offset = viva_parse_body_offset(&walker->reader);
            return VIVA_PARSE_PAUSED;
        }
        if (!element(walker, rows, kind)) return VIVA_PARSE_BROKEN;
        if (walker->failed) return VIVA_PARSE_FAILED;
    }
}
