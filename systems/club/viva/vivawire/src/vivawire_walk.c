#include <string.h>

#include "systems/club/viva/vivawire/src/vivawire_internal.h"

void *viva_walk_alloc(viva_walk_t *walk, size_t bytes) {
    void *block = core_arena_alloc(walk->arena, bytes, sizeof(uint64_t));
    if (block != NULL) memset(block, 0, bytes);
    return block;
}

void viva_count_skip(viva_walk_t *walk) {
    if (walk->done.skipped < UINT32_MAX) walk->done.skipped++;
}

bool viva_walk_to_key(viva_walk_t *walk, const char *key, jpull_kind_t *kind) {
    const char *const keys[1] = {key};
    for (;;) {
        bool found;
        if (viva_reader_next(&walk->reader) != JP_KEY) return false;
        found = viva_key_index(&walk->reader.tok, keys, 1) == 0;
        *kind = viva_reader_next(&walk->reader);
        if (found) return true;
        if (!viva_reader_skip(&walk->reader, *kind)) return false;
    }
}

bool viva_walk_object(viva_walk_t *walk, void *row, const viva_rows_t *rows, bool *repeated) {
    uint32_t seen = 0;
    for (;;) {
        jpull_kind_t kind = viva_reader_next(&walk->reader);
        viva_take_t take = VIVA_TAKE_SKIP;
        uint8_t key;
        if (kind == JP_END_OBJ) return true;
        if (kind != JP_KEY) return false;
        key = viva_key_index(&walk->reader.tok, rows->keys, rows->n_keys);
        if (key < rows->n_keys && (seen & (1u << key)) != 0) *repeated = true;
        if (key < rows->n_keys) seen |= 1u << key;
        kind = viva_reader_next(&walk->reader);
        if (key < rows->n_keys) take = rows->field(walk, row, key, kind);
        if (take == VIVA_TAKE_FAIL) return false;
        if (take == VIVA_TAKE_SKIP && !viva_reader_skip(&walk->reader, kind)) return false;
    }
}

static bool element(viva_walk_t *walk, void *row, const viva_rows_t *rows, jpull_kind_t kind) {
    bool repeated = false;
    if (walk->done.rows < UINT32_MAX) walk->done.rows++;
    if (kind != JP_BEGIN_OBJ) {
        viva_count_skip(walk);
        return viva_reader_skip(&walk->reader, kind);
    }
    memset(row, 0, rows->row_bytes);
    if (!viva_walk_object(walk, row, rows, &repeated)) return false;
    rows->row_end(walk, row, repeated);
    return !walk->failed;
}

bool viva_walk_array(viva_walk_t *walk, void *row, const viva_rows_t *rows) {
    for (;;) {
        jpull_kind_t kind = viva_reader_next(&walk->reader);
        if (kind == JP_END_ARR) return true;
        if (kind == JP_ERROR || kind == JP_END || kind == JP_END_OBJ || kind == JP_KEY) return false;
        if (!element(walk, row, rows, kind)) return false;
    }
}

static const ev_type_t *row_in(const ev_type_t *table, size_t count, uint16_t type) {
    size_t index;
    for (index = 0; index < count; index++) {
        if (table[index].id == type) return &table[index];
    }
    return NULL;
}

static const ev_type_t *row_of(uint16_t type) {
    if (type == CARDPAY_PUT_SALE || type == CARDPAY_PUT_TAKEN_UP_TO) return row_in(cardpay_types, cardpay_n_types, type);
    if (type >= WALLET_PUT_BALANCE && type <= WALLET_PUT_TXN) return row_in(wallet_types, wallet_n_types, type);
    return NULL;
}

bool viva_issue(viva_walk_t *walk, uint16_t type, const void *payload, size_t bytes) {
    ev_t command;
    const ev_type_t *row = row_of(type);
    if (walk->failed) return false;
    if (row == NULL || !ev_put(&command, row, payload, bytes) || !walk->out->command(walk->out->ctx, &command)) {
        walk->failed = true;
        return false;
    }
    return true;
}
