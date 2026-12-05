#include <string.h>

#include "systems/outside/icash/icash_parse_receipts/src/icash_parse_receipts_part.h"

static const char *const data_key[] = {"data"};

static const char *const list_key[] = {"Data"};

static const uint32_t most_of_kind[RECEIPTS_KINDS] = {ICASH_PARSE_RECEIPTS_EMITS_MAX, 1, ICASH_PARSE_RECEIPTS_EMITS_MAX};

static bool to_key(receipts_reader *reader, const char *const *key, jpull_kind_t *kind) {
    for (;;) {
        jpull_kind_t found_kind = icash_parse_receipts_reader_next(reader);
        bool found;
        if (found_kind != JP_KEY) return false;
        found = icash_parse_receipts_key_index(&reader->token, key, 1) == 0;
        *kind = icash_parse_receipts_reader_next(reader);
        if (found) return true;
        if (!icash_parse_receipts_reader_skip(reader, *kind)) return false;
    }
}

bool icash_parse_receipts_to_data(receipts_reader *reader, jpull_kind_t *kind) {
    if (icash_parse_receipts_reader_next(reader) != JP_BEGIN_OBJ) return false;
    return to_key(reader, data_key, kind);
}

static bool to_list(receipts_reader *reader) {
    jpull_kind_t kind;
    if (!icash_parse_receipts_to_data(reader, &kind) || kind != JP_BEGIN_OBJ) return false;
    return to_key(reader, list_key, &kind) && kind == JP_BEGIN_ARR;
}

static void mark_key(uint32_t *seen, uint8_t key, uint8_t count, bool *repeated) {
    if (key >= count) return;
    if ((*seen & (1u << key)) != 0) *repeated = true;
    *seen |= 1u << key;
}

bool icash_parse_receipts_members(receipts_run *run, const receipts_fields *fields, bool *repeated) {
    uint32_t seen = 0;
    for (;;) {
        jpull_kind_t kind = icash_parse_receipts_reader_next(&run->reader);
        uint8_t key, take = RECEIPTS_TAKE_SKIP;
        if (kind == JP_END_OBJ) return true;
        if (kind != JP_KEY) return false;
        key = icash_parse_receipts_key_index(&run->reader.token, fields->keys, fields->count);
        mark_key(&seen, key, fields->count, repeated);
        kind = icash_parse_receipts_reader_next(&run->reader);
        if (key < fields->count) take = fields->field(run, key, kind);
        if (take == RECEIPTS_TAKE_FAIL) return false;
        if (take == RECEIPTS_TAKE_SKIP && !icash_parse_receipts_reader_skip(&run->reader, kind)) return false;
    }
}

static void count_row(receipts_run *run) {
    if (run->done.rows < UINT32_MAX) run->done.rows++;
}

static uint8_t object_row(receipts_run *run, const receipts_fields *fields) {
    bool repeated = false;
    uint8_t ended;
    memset(&run->row, 0, sizeof run->row);
    if (!icash_parse_receipts_members(run, fields, &repeated)) return RECEIPTS_ROW_FAIL;
    ended = icash_parse_receipts_listing_row(run, repeated);
    if (ended == RECEIPTS_ROW_GO_ON) count_row(run);
    return ended;
}

static uint8_t element(receipts_run *run, jpull_kind_t kind, const receipts_fields *fields) {
    uint64_t offset = run->reader.token.offset + run->shift;
    if (run->reader.token.offset > ICASH_WALK_BYTES_MAX || offset > ICASH_WALK_BYTES_MAX) return RECEIPTS_ROW_FAIL;
    if (run->resumed && run->done.rows == run->from_row && offset != run->from_offset) return RECEIPTS_ROW_FAIL;
    run->row_offset = (uint32_t)offset;
    if (kind == JP_BEGIN_OBJ) return object_row(run, fields);
    if (!icash_parse_receipts_reader_skip(&run->reader, kind)) return RECEIPTS_ROW_FAIL;
    run->done.skipped++;
    count_row(run);
    return RECEIPTS_ROW_GO_ON;
}

bool icash_parse_receipts_walk_rows(receipts_run *run, const receipts_fields *fields) {
    if (!to_list(&run->reader)) return false;
    for (;;) {
        jpull_kind_t kind = icash_parse_receipts_reader_next(&run->reader);
        uint8_t ended;
        if (kind == JP_END_ARR) return true;
        if (kind == JP_ERROR || kind == JP_END) return false;
        ended = element(run, kind, fields);
        if (ended == RECEIPTS_ROW_FAIL) return false;
        if (ended == RECEIPTS_ROW_STOP) {
            run->stopped = true;
            run->next_offset = run->row_offset;
            return true;
        }
    }
}

bool icash_parse_receipts_room(const receipts_run *run, uint32_t puts, uint32_t listed) {
    uint32_t put_room = most_of_kind[RECEIPTS_KIND_PUT_RECEIPT] - run->emitted[RECEIPTS_KIND_PUT_RECEIPT];
    uint32_t listed_room = most_of_kind[RECEIPTS_KIND_LISTED] - run->emitted[RECEIPTS_KIND_LISTED];
    return puts <= put_room && listed <= listed_room;
}

static bool emit_kind(ev_out *out, uint8_t which, const void *record) {
    switch (which) {
    case RECEIPTS_KIND_PUT_RECEIPT: return icash_parse_receipts_emit_put_receipt(out, record);
    case RECEIPTS_KIND_TAKEN_UP_TO: return icash_parse_receipts_emit_put_taken_up_to(out, record);
    default: return icash_parse_receipts_emit_listed(out, record);
    }
}

bool icash_parse_receipts_issue(receipts_run *run, uint8_t which, const void *record) {
    if (run->failed || which >= RECEIPTS_KINDS) return false;
    if (run->emitted[which] >= most_of_kind[which] || !emit_kind(run->out, which, record)) {
        run->failed = true;
        return false;
    }
    run->emitted[which]++;
    if (run->commands < UINT32_MAX) run->commands++;
    return true;
}
