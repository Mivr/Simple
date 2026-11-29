#include <string.h>

#include "systems/club/d1/d1wire/src/d1wire_internal.h"

enum { MS_PER_S = 1000 };

static const uint32_t resv_optional = 1u << D1_COL_CANCELLED | 1u << D1_COL_K;

static bool resv_valid(const d1_walk_t *walk) {
    const d1_row_t *row = &walk->row;
    uint32_t need = walk->columns & ~resv_optional;
    if ((row->seen & walk->columns) != walk->columns || (row->good & need) != need || (row->bad & need) != 0) {
        return false;
    }
    return row->status != RESV_CANCELLED || d1_column_ok(walk, D1_COL_CANCELLED);
}

static uint8_t text_bits(const d1_row_t *row) {
    uint8_t bits = 0;
    for (size_t field = 0; field < RESV_TEXT_FIELDS; field++) {
        if (row->text_len[field] > 0) bits = (uint8_t)(bits | 1u << field);
    }
    return bits;
}

static void core_of(const d1_row_t *row, resv_core_t *core) {
    int64_t created = row->created_ms / MS_PER_S, updated = row->updated_ms / MS_PER_S;
    memset(core, 0, sizeof *core);
    memcpy(core->id, row->ident, D1_ID_BYTES);
    memcpy(core->event, row->event, D1_ID_BYTES);
    memcpy(core->table, row->table, RESV_TABLE_BYTES);
    core->created_utc = created;
    core->updated_utc = updated > created ? updated : created;
    core->arrival_min = row->arrival_min;
    core->party = row->party;
    core->status = row->status;
    memcpy(core->lang, row->lang, sizeof core->lang);
    core->texts = text_bits(row);
}

static bool issue_parts(d1_walk_t *walk, core_str_t text, uint8_t field) {
    textparts_part_t part;
    size_t parts = textparts_count(text);
    for (size_t pos = 0; pos < parts; pos++) {
        if (!textparts_make(text, pos, &part)) {
            walk->stopped = true;
            return false;
        }
        memcpy(part.owner, walk->row.ident, D1_ID_BYTES);
        part.field = field;
        if (!d1_issue(walk, RESV_PUT_TEXT, &part, sizeof part)) return false;
    }
    return true;
}

static bool issue_resv(d1_walk_t *walk) {
    const d1_row_t *row = &walk->row;
    resv_core_t core;
    resv_cancelled_t cancelled;
    core_of(row, &core);
    if (!d1_issue(walk, RESV_PUT, &core, sizeof core)) return false;
    if (row->status == RESV_CANCELLED && row->cancelled_set) {
        memcpy(cancelled.id, row->ident, D1_ID_BYTES);
        cancelled.cancelled_utc = row->cancelled_ms / MS_PER_S;
        if (!d1_issue(walk, RESV_PUT_CANCELLED, &cancelled, sizeof cancelled)) return false;
    }
    for (size_t field = 0; field < RESV_TEXT_FIELDS; field++) {
        core_str_t text = d1_row_text(row, field);
        if (text.len > 0 && !issue_parts(walk, text, (uint8_t)(field + 1))) return false;
    }
    return true;
}

static bool paging_key(d1_walk_t *walk) {
    if (!d1_column_ok(walk, D1_COL_ID) || !d1_column_ok(walk, D1_COL_K)) {
        walk->stopped = true;
        return false;
    }
    walk->last_ms = walk->row.k_ms;
    memcpy(walk->last_row, walk->row.ident, D1_ID_BYTES);
    return true;
}

static void note_checked(d1_walk_t *walk, bool valid) {
    const d1_row_t *row = &walk->row;
    d1_checked_row_t *checked = &walk->checked;
    d1_arg_change_t arg;
    memcpy(&arg, walk->arg, sizeof arg);
    if (checked->present || !d1_column_ok(walk, D1_COL_ID) || memcmp(row->ident, arg.resv, D1_ID_BYTES) != 0) return;
    checked->present = true;
    checked->valid = valid;
    checked->status = row->status;
    checked->party = row->party;
    checked->arrival_min = row->arrival_min;
    memcpy(checked->table, row->table, RESV_TABLE_BYTES);
    checked->notes_hash = d1wire_notes_hash(d1_row_text(row, RESV_TEXT_NOTES - 1));
}

static void note_order(d1_walk_t *walk) {
    walk->last_good = d1_column_ok(walk, D1_COL_ID);
    if (walk->last_good) memcpy(walk->last_row, walk->row.ident, D1_ID_BYTES);
}

void d1_resv_end(d1_walk_t *walk) {
    bool valid = resv_valid(walk);
    if (walk->operation == D1_OP_RESV_CHANGED && !paging_key(walk)) return;
    if (walk->operation == D1_OP_RESV_ALL) note_order(walk);
    if (walk->operation == D1_OP_CHECK) note_checked(walk, valid);
    if (!valid) {
        walk->skipped = d1_one_more(walk->skipped);
        return;
    }
    if (!issue_resv(walk)) return;
    memcpy(walk->after_issued, walk->row.ident, D1_ID_BYTES);
    walk->flags |= D1_PAGE_ISSUED_ANY;
}
