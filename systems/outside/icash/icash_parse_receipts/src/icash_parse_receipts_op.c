#include <string.h>

#include "systems/outside/icash/icash_parse_receipts/src/icash_parse_receipts_part.h"

static uint8_t status_of(core_str_t text) {
    if (icash_parse_receipts_text_is(text, "NORMAL")) return RECEIPTS_ROW_NORMAL;
    if (icash_parse_receipts_text_is(text, "DELETED")) return RECEIPTS_ROW_DELETED;
    if (icash_parse_receipts_text_is(text, "POS_OPEN")) return RECEIPTS_ROW_POS_OPEN;
    if (icash_parse_receipts_text_is(text, "TEMP")) return RECEIPTS_ROW_TEMP;
    return RECEIPTS_ROW_UNKNOWN;
}

static uint8_t kind_of(core_str_t text) {
    if (icash_parse_receipts_text_is(text, "Sell")) return MONEY_RECEIPT_SALE;
    if (icash_parse_receipts_text_is(text, "ReturnClient")) return MONEY_RECEIPT_REFUND;
    return 0;
}

static bool time_of(const receipts_reader *reader, jpull_kind_t kind, int64_t *utc) {
    core_str_t text;
    return icash_parse_receipts_value_string(reader, kind, &text) && icash_parse_receipts_local_utc(text, utc);
}

static bool payed_of(const receipts_reader *reader, jpull_kind_t kind, int64_t *cents) {
    if (kind == JP_NULL) {
        *cents = 0;
        return true;
    }
    if (!icash_parse_receipts_value_cents(reader, kind, cents)) return false;
    if (*cents < 0) *cents = -*cents;
    return true;
}

static void op_text(const receipts_reader *reader, receipts_op_row *row, uint8_t key, jpull_kind_t kind) {
    core_str_t text;
    if (!icash_parse_receipts_value_string(reader, kind, &text)) return;
    if (key == RECEIPTS_KEY_STATUS) row->status = status_of(text);
    if (key == RECEIPTS_KEY_TYPE) row->kind = kind_of(text);
}

static void op_time(const receipts_reader *reader, receipts_op_row *row, uint8_t key, jpull_kind_t kind) {
    if (key == RECEIPTS_KEY_COMPLETE) row->complete_ok = time_of(reader, kind, &row->complete_utc);
    if (key == RECEIPTS_KEY_POS_COMPLETE) row->pos_complete_ok = time_of(reader, kind, &row->pos_complete_utc);
    if (key == RECEIPTS_KEY_CREATE) row->create_ok = time_of(reader, kind, &row->create_utc);
}

static bool is_time(uint8_t key) {
    return key == RECEIPTS_KEY_COMPLETE || key == RECEIPTS_KEY_POS_COMPLETE || key == RECEIPTS_KEY_CREATE;
}

uint8_t icash_parse_receipts_op_field(receipts_run *run, uint8_t key, jpull_kind_t kind) {
    const receipts_reader *reader = &run->reader;
    receipts_op_row *row = &run->row.base;
    if (key == RECEIPTS_KEY_ID) row->receipt_ok = icash_parse_receipts_value_u32(reader, kind, false, &row->receipt);
    else if (key == RECEIPTS_KEY_REGISTER) row->reg_ok = icash_parse_receipts_value_u32(reader, kind, false, &row->reg_id);
    else if (key == RECEIPTS_KEY_PAYED) row->bad = !payed_of(reader, kind, &row->payed_cents) || row->bad;
    else if (is_time(key)) op_time(reader, row, key, kind);
    else op_text(reader, row, key, kind);
    return RECEIPTS_TAKE_SKIP;
}

static bool held(const uint32_t *ids, uint8_t count, uint32_t value) {
    uint8_t bound = count < ICASH_PARSE_RECEIPTS_MAP_IDS ? count : ICASH_PARSE_RECEIPTS_MAP_IDS;
    for (uint8_t index = 0; index < bound; index++) {
        if (ids[index] == value) return true;
    }
    return false;
}

uint8_t icash_parse_receipts_register_of(const icash_parse_receipts_tills *tills, const receipts_op_row *row) {
    if (!row->reg_ok) return MONEY_REG_OTHER;
    if (held(tills->door, tills->door_count, row->reg_id)) return MONEY_REG_DOOR;
    if (held(tills->bar, tills->bar_count, row->reg_id)) return MONEY_REG_BAR;
    return MONEY_REG_OTHER;
}

bool icash_parse_receipts_pay_type_in(const uint32_t *ids, uint8_t count, uint32_t value) {
    return held(ids, count, value);
}

bool icash_parse_receipts_kind_ok(const receipts_op_row *row) {
    return row->kind == MONEY_RECEIPT_SALE || row->kind == MONEY_RECEIPT_REFUND;
}
