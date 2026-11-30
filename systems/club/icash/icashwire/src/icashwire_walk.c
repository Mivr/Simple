#include <string.h>

#include "systems/club/icash/icashwire/src/icashwire_internal.h"

static const char *const data_key[] = {"data"};

static const char *const list_key[] = {"Data"};

static bool to_key(icash_reader_t *reader, const char *const *key, jpull_kind_t *kind) {
    for (;;) {
        jpull_kind_t found_kind = icash_reader_next(reader);
        bool found;
        if (found_kind != JP_KEY) return false;
        found = icash_key_index(&reader->tok, key, 1) == 0;
        *kind = icash_reader_next(reader);
        if (found) return true;
        if (!icash_reader_skip(reader, *kind)) return false;
    }
}

void *icash_walk_alloc(icash_walk_t *walk, size_t bytes) {
    void *block = core_arena_alloc(walk->arena, bytes, sizeof(uint64_t));
    if (block != NULL) memset(block, 0, bytes);
    return block;
}

bool icash_walk_to_data(icash_walk_t *walk, jpull_kind_t *kind) {
    if (icash_reader_next(&walk->reader) != JP_BEGIN_OBJ) return false;
    return to_key(&walk->reader, data_key, kind);
}

static bool walk_members(icash_walk_t *walk, void *row, const icash_fields_t *fields, bool *repeated, bool all_keys) {
    uint32_t seen = 0;
    for (;;) {
        jpull_kind_t kind = icash_reader_next(&walk->reader);
        uint8_t key;
        icash_take_t take = ICASH_TAKE_SKIP;
        if (kind == JP_END_OBJ) return true;
        if (kind != JP_KEY) return false;
        key = icash_key_index(&walk->reader.tok, fields->keys, fields->n_keys);
        if (key < fields->n_keys && (seen & (1u << key)) != 0) *repeated = true;
        if (key < fields->n_keys) seen |= 1u << key;
        kind = icash_reader_next(&walk->reader);
        if (key < fields->n_keys || all_keys) take = fields->field(walk, row, key, kind);
        if (take == ICASH_TAKE_FAIL) return false;
        if (take == ICASH_TAKE_SKIP && !icash_reader_skip(&walk->reader, kind)) return false;
    }
}

bool icash_walk_object(icash_walk_t *walk, void *row, const icash_fields_t *fields, bool *repeated) {
    return walk_members(walk, row, fields, repeated, false);
}

typedef struct {
    void *row;
    size_t row_bytes;
    const icash_fields_t *fields;
    void (*row_end)(icash_walk_t *walk, void *row, bool repeated);
    bool all_keys;
} icash_rows_t;

static bool list_element(icash_walk_t *walk, jpull_kind_t kind, const icash_rows_t *rows) {
    bool repeated = false;
    if (walk->done.rows < UINT32_MAX) walk->done.rows++;
    if (kind != JP_BEGIN_OBJ) {
        walk->done.skipped++;
        return icash_reader_skip(&walk->reader, kind);
    }
    memset(rows->row, 0, rows->row_bytes);
    if (!walk_members(walk, rows->row, rows->fields, &repeated, rows->all_keys)) return false;
    rows->row_end(walk, rows->row, repeated);
    return !walk->failed;
}

static bool walk_rows(icash_walk_t *walk, const icash_rows_t *rows) {
    jpull_kind_t kind;
    if (!icash_walk_to_data(walk, &kind) || kind != JP_BEGIN_OBJ) return false;
    if (!to_key(&walk->reader, list_key, &kind) || kind != JP_BEGIN_ARR) return false;
    for (;;) {
        kind = icash_reader_next(&walk->reader);
        if (kind == JP_END_ARR) return true;
        if (kind == JP_ERROR || kind == JP_END) return false;
        if (!list_element(walk, kind, rows)) return false;
    }
}

bool icash_walk_list(icash_walk_t *walk, void *row, size_t row_bytes, const icash_fields_t *fields,
                     void (*row_end)(icash_walk_t *walk, void *row, bool repeated)) {
    icash_rows_t rows = {row, row_bytes, fields, row_end, false};
    return walk_rows(walk, &rows);
}

bool icash_walk_list_all(icash_walk_t *walk, void *row, size_t row_bytes, const icash_fields_t *fields,
                         void (*row_end)(icash_walk_t *walk, void *row, bool repeated)) {
    icash_rows_t rows = {row, row_bytes, fields, row_end, true};
    return walk_rows(walk, &rows);
}

bool icash_last_page(const icash_walk_t *walk, const icash_survey_t *survey) {
    if (walk->done.rows < ICASH_PAGE_ROWS) return true;
    return survey->total_ok && (uint64_t)walk->arg.offset + walk->done.rows >= survey->total;
}

icash_page_t icash_list_page(const icash_walk_t *walk, const icash_survey_t *survey) {
    uint64_t seen = (uint64_t)walk->arg.offset + walk->done.rows;
    if (!survey->total_ok) return walk->done.rows < ICASH_PAGE_ROWS ? ICASH_PAGE_END_UNKNOWN : ICASH_PAGE_MORE;
    if (seen == survey->total) return ICASH_PAGE_COMPLETE;
    if (seen > survey->total) return ICASH_PAGE_END_UNKNOWN;
    return walk->done.rows == 0 ? ICASH_PAGE_EMPTY_EARLY : ICASH_PAGE_MORE;
}

static const ev_type_t *row_of(uint16_t type) {
    size_t index;
    if (type >= CLUB_BASE_POS && type < CLUB_BASE_POS + CLUB_FACTS_AT) return pos_type(type);
    for (index = 0; index < sales_n_types; index++) {
        if (sales_types[index].id == type) return &sales_types[index];
    }
    return icash_type(type);
}

bool icash_issue(icash_walk_t *walk, uint16_t type, const void *payload, size_t bytes) {
    ev_t command;
    if (walk->failed) return false;
    if (!ev_put(&command, row_of(type), payload, bytes) || !walk->out->command(walk->out->ctx, &command)) {
        walk->failed = true;
        return false;
    }
    return true;
}

bool icash_chunk_flush(icash_walk_t *walk, icash_chunk_t *chunk, bool end) {
    icash_listed_t listed;
    memset(&listed, 0, sizeof listed);
    listed.pass = chunk->pass;
    listed.n = chunk->count;
    memcpy(listed.ids, chunk->ids, sizeof listed.ids);
    if (chunk->pass == ICASH_PASS_OPEN) {
        listed.prev_id = chunk->prev;
        listed.flags = (uint8_t)((end ? ICASH_LISTED_END : 0) | (chunk->unsorted ? ICASH_LISTED_UNSORTED : 0));
    }
    if (chunk->count > 0) chunk->prev = chunk->ids[chunk->count - 1u];
    chunk->count = 0;
    memset(chunk->ids, 0, sizeof chunk->ids);
    return icash_issue(walk, ICASH_LISTED, &listed, sizeof listed);
}

bool icash_chunk_add(icash_walk_t *walk, icash_chunk_t *chunk, uint32_t receipt) {
    if (chunk->unsorted || receipt <= chunk->last) chunk->unsorted = true;
    chunk->last = receipt;
    if (chunk->count == ICASH_LISTED_IDS && !icash_chunk_flush(walk, chunk, false)) return false;
    chunk->ids[chunk->count++] = receipt;
    return true;
}
