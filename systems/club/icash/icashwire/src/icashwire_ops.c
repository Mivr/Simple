#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/icash/icashwire/src/icashwire_internal.h"

enum { K_ID, K_STATUS, K_TYPE, K_COMPLETE, K_POS_COMPLETE, K_CREATE, K_REGISTER, K_PAYED, K_COUNT };

typedef struct {
    icash_chunk_t chunk;
    uint32_t last_read;
    int64_t newest_utc;
} op_state_t;

static const char *const op_keys[K_COUNT] = {
    "OperationID",         "OperationStatus",     "OperationType",           "OperationCompleteDate",
    "OperationPosCompleteDate", "OperationCreateDate", "OperationCashRegisterID", "OperationPayedSum",
};

static uint8_t status_of(core_str_t text) {
    if (icash_text_is(text, "NORMAL")) return ICASH_ROW_STATUS_NORMAL;
    if (icash_text_is(text, "DELETED")) return ICASH_ROW_STATUS_DELETED;
    if (icash_text_is(text, "POS_OPEN")) return ICASH_ROW_STATUS_POS_OPEN;
    if (icash_text_is(text, "TEMP")) return ICASH_ROW_STATUS_TEMP;
    return ICASH_ROW_STATUS_UNKNOWN;
}

static uint8_t kind_of(core_str_t text) {
    if (icash_text_is(text, "Sell")) return SALES_KIND_SALE;
    if (icash_text_is(text, "ReturnClient")) return SALES_KIND_REFUND;
    return 0;
}

static bool time_of(const icash_reader_t *reader, jpull_kind_t kind, int64_t *utc) {
    core_str_t text;
    return icash_value_string(reader, kind, &text) && icash_local_utc(text, utc);
}

static bool payed_of(const icash_reader_t *reader, jpull_kind_t kind, int64_t *cents) {
    if (kind == JP_NULL) {
        *cents = 0;
        return true;
    }
    if (!icash_value_cents(reader, kind, cents)) return false;
    if (*cents < 0) *cents = -*cents;
    return true;
}

static void op_text(const icash_reader_t *reader, icash_op_row_t *row, uint8_t key, jpull_kind_t kind) {
    core_str_t text;
    if (!icash_value_string(reader, kind, &text)) return;
    if (key == K_STATUS) row->status = status_of(text);
    if (key == K_TYPE) row->kind = kind_of(text);
}

icash_take_t icash_op_field(icash_walk_t *walk, icash_op_row_t *row, uint8_t key, jpull_kind_t kind) {
    const icash_reader_t *reader = &walk->reader;
    switch (key) {
    case K_ID: row->receipt_ok = icash_value_u32(reader, kind, false, &row->receipt); break;
    case K_COMPLETE: row->complete_ok = time_of(reader, kind, &row->complete_utc); break;
    case K_POS_COMPLETE: row->pos_complete_ok = time_of(reader, kind, &row->pos_complete_utc); break;
    case K_CREATE: row->create_ok = time_of(reader, kind, &row->create_utc); break;
    case K_REGISTER: row->reg_ok = icash_value_u32(reader, kind, false, &row->reg_id); break;
    case K_PAYED: row->bad = !payed_of(reader, kind, &row->payed_cents) || row->bad; break;
    default: op_text(reader, row, key, kind); break;
    }
    return ICASH_TAKE_SKIP;
}

static icash_take_t op_field(icash_walk_t *walk, void *row, uint8_t key, jpull_kind_t kind) {
    return icash_op_field(walk, row, key, kind);
}

const icash_fields_t icash_op_fields = {op_keys, K_COUNT, op_field};

static bool held(const uint32_t *ids, uint8_t count, uint32_t value) {
    uint8_t index;
    for (index = 0; index < count; index++) {
        if (ids[index] == value) return true;
    }
    return false;
}

uint8_t icash_register_of(const icash_map_t *map, const icash_op_row_t *row) {
    if (!row->reg_ok) return SALES_REG_OTHER;
    if (held(map->door, map->n_door < ICASH_MAP_IDS ? map->n_door : ICASH_MAP_IDS, row->reg_id)) return SALES_REG_DOOR;
    if (held(map->bar, map->n_bar < ICASH_MAP_IDS ? map->n_bar : ICASH_MAP_IDS, row->reg_id)) return SALES_REG_BAR;
    return SALES_REG_OTHER;
}

bool icash_row_kind_ok(const icash_op_row_t *row) {
    return row->kind == SALES_KIND_SALE || row->kind == SALES_KIND_REFUND;
}

static bool put_list_receipt(icash_walk_t *walk, const icash_op_row_t *row, uint8_t status, int64_t night_utc) {
    sales_receipt_t receipt;
    memset(&receipt, 0, sizeof receipt);
    receipt.receipt = row->receipt;
    receipt.night = eutime_night(night_utc, CLUB_UTC_OFFSET_S);
    receipt.other_cents = status == SALES_STATUS_OPEN ? icash_clamp_i32(row->payed_cents) : 0;
    receipt.reg = icash_register_of(&walk->session->map, row);
    receipt.status = status;
    receipt.kind = row->kind;
    if (!icash_issue(walk, SALES_PUT_RECEIPT, &receipt, sizeof receipt)) return false;
    walk->done.put++;
    return true;
}

static bool row_usable(icash_walk_t *walk, const icash_op_row_t *row, bool repeated, uint8_t status) {
    op_state_t *state = walk->pass;
    if (row->receipt_ok) state->last_read = row->receipt;
    if (!repeated && !row->bad && row->receipt_ok && row->status == status && icash_row_kind_ok(row)) return true;
    walk->done.skipped++;
    return false;
}

static void completed_end(icash_walk_t *walk, void *row_bytes, bool repeated) {
    const icash_op_row_t *row = row_bytes;
    op_state_t *state = walk->pass;
    if (!row_usable(walk, row, repeated, ICASH_ROW_STATUS_NORMAL)) return;
    if (!row->complete_ok) {
        walk->done.skipped++;
        return;
    }
    if (row->complete_utc > state->newest_utc) state->newest_utc = row->complete_utc;
    if (!icash_chunk_add(walk, &state->chunk, row->receipt)) walk->failed = true;
}

static void deleted_end(icash_walk_t *walk, void *row_bytes, bool repeated) {
    const icash_op_row_t *row = row_bytes;
    if (!row_usable(walk, row, repeated, ICASH_ROW_STATUS_DELETED)) return;
    if (!row->complete_ok && !row->create_ok) {
        walk->done.skipped++;
        return;
    }
    if (!put_list_receipt(walk, row, SALES_STATUS_VOID, row->complete_ok ? row->complete_utc : row->create_utc)) {
        walk->failed = true;
    }
}

static void open_end(icash_walk_t *walk, void *row_bytes, bool repeated) {
    const icash_op_row_t *row = row_bytes;
    op_state_t *state = walk->pass;
    if (!row_usable(walk, row, repeated, ICASH_ROW_STATUS_POS_OPEN)) return;
    if (!row->create_ok) {
        walk->done.skipped++;
        return;
    }
    if (!put_list_receipt(walk, row, SALES_STATUS_OPEN, row->create_utc)) return;
    if (!icash_chunk_add(walk, &state->chunk, row->receipt)) walk->failed = true;
}

static bool run_pass(icash_walk_t *walk, op_state_t *state, uint8_t pass,
                     void (*row_end)(icash_walk_t *, void *, bool)) {
    icash_op_row_t row;
    memset(state, 0, sizeof *state);
    state->chunk.pass = pass;
    state->chunk.prev = walk->arg.prev_id;
    state->chunk.last = walk->arg.prev_id;
    state->chunk.unsorted = pass == ICASH_PASS_OPEN && (walk->arg.flags & ICASH_ARG_UNSORTED) != 0;
    state->last_read = walk->arg.prev_id;
    walk->pass = state;
    if (!icash_walk_list(walk, &row, sizeof row, &icash_op_fields, row_end)) return false;
    walk->done.last_id = state->last_read;
    return true;
}

bool icash_parse_completed(icash_walk_t *walk, const icash_survey_t *survey) {
    op_state_t state;
    if (walk->arg.mark_utc > 0) {
        sales_taken_up_to_t mark = {walk->arg.mark_utc};
        if (!icash_issue(walk, SALES_PUT_TAKEN_UP_TO, &mark, sizeof mark)) return false;
    }
    if (!run_pass(walk, &state, ICASH_PASS_COMPLETED, completed_end)) return false;
    walk->done.newest_utc = state.newest_utc;
    if (icash_last_page(walk, survey)) walk->done.flags |= ICASH_DONE_END;
    return state.chunk.count == 0 || icash_chunk_flush(walk, &state.chunk, false);
}

bool icash_parse_deleted(icash_walk_t *walk, const icash_survey_t *survey) {
    op_state_t state;
    if (!run_pass(walk, &state, 0, deleted_end)) return false;
    if (icash_last_page(walk, survey)) walk->done.flags |= ICASH_DONE_END;
    return true;
}

bool icash_parse_open(icash_walk_t *walk, const icash_survey_t *survey) {
    op_state_t state;
    bool end;
    if (!run_pass(walk, &state, ICASH_PASS_OPEN, open_end)) return false;
    end = icash_last_page(walk, survey);
    walk->done.last_id = state.chunk.last;
    if (state.chunk.unsorted) walk->done.flags |= ICASH_DONE_UNSORTED;
    if (end) walk->done.flags |= ICASH_DONE_END;
    return (state.chunk.count == 0 && !end) || icash_chunk_flush(walk, &state.chunk, end);
}
