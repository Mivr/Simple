#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/viva/viva_parse/src/viva_parse_glue.h"

enum {
    SALE_ID, SALE_INS_DATE, SALE_STATUS, SALE_TYPE, SALE_AMOUNT, SALE_TIP, SALE_COMMISSION, SALE_TERMINAL, SALE_PARENT,
    SALE_CURRENCY, SALE_KEYS
};

enum { TYPE_ID, TYPE_KEYS, TYPE_ID_MOST = 255 };

static const char *const sale_keys[SALE_KEYS] = {"TransactionId", "InsDate",    "StatusId",         "TransactionType",
                                                 "Amount",        "TipAmount",  "Commission",       "SourceTerminalId",
                                                 "ParentId",      "CurrencyCode"};

static const char *const type_keys[TYPE_KEYS] = {"TransactionTypeId"};

static int type_field(viva_parse_walker *walker, uint8_t key, jpull_kind_t kind) {
    uint64_t value;
    if (key == TYPE_ID && viva_parse_value_u64(&walker->reader, kind, TYPE_ID_MOST, &value)) {
        walker->sale.sale.type = (uint8_t)value;
        walker->sale.type_ok = true;
    }
    return VIVA_PARSE_TAKE_SKIP;
}

static void type_end(viva_parse_walker *walker, bool repeated) {
    if (repeated) walker->sale.bad = true;
}

static int take_type(viva_parse_walker *walker, jpull_kind_t kind) {
    viva_parse_member member = {.seen = 0, .key = 0, .kind = JP_END, .repeated = false};
    int32_t next = VIVA_PARSE_MEMBER_VALUE;
    if (kind != JP_BEGIN_OBJ) return VIVA_PARSE_TAKE_SKIP;
    while (next == VIVA_PARSE_MEMBER_VALUE) {
        next = viva_parse_member_next(walker, type_keys, TYPE_KEYS, &member);
        if (next != VIVA_PARSE_MEMBER_VALUE) continue;
        if (!viva_parse_member_taken(walker, &member, type_field(walker, member.key, member.kind))) return VIVA_PARSE_TAKE_FAIL;
    }
    if (next != VIVA_PARSE_MEMBER_END) return VIVA_PARSE_TAKE_FAIL;
    type_end(walker, member.repeated);
    return VIVA_PARSE_TAKE_DONE;
}

static void take_time(viva_parse_walker *walker, jpull_kind_t kind) {
    viva_parse_sale_row *row = &walker->sale;
    core_str_t text;
    int64_t utc;
    int32_t night;
    if (!viva_parse_value_string(&walker->reader, kind, &text) || !viva_parse_time_utc(text, &utc)) return;
    night = eutime_night(utc, VIVA_PARSE_UTC_OFFSET_S);
    if (night < BANK_DAY_MIN || night > BANK_DAY_MAX) return;
    row->sale.ins_utc = utc;
    row->sale.night = night;
    row->time_ok = true;
}

static void take_parent(viva_parse_walker *walker, jpull_kind_t kind) {
    core_str_t text;
    uint8_t parent[VIVA_PARSE_ID_BYTES];
    if (kind == JP_NULL) return;
    if (viva_parse_value_string(&walker->reader, kind, &text) && viva_parse_uuid(text, parent)) {
        walker->sale.sale.flags |= BANK_SALE_HAS_PARENT;
    } else {
        walker->sale.bad = true;
    }
}

static void take_texts(viva_parse_walker *walker, uint8_t key, jpull_kind_t kind) {
    viva_parse_sale_row *row = &walker->sale;
    core_str_t text;
    if (key == SALE_ID) {
        row->id_ok = viva_parse_value_string(&walker->reader, kind, &text) && viva_parse_uuid(text, row->sale.sale_id);
    }
    if (key == SALE_STATUS && viva_parse_value_string(&walker->reader, kind, &text)) {
        row->sale.status = viva_parse_status_code(text);
        row->status_ok = row->sale.status != 0;
    }
    if (key == SALE_PARENT) take_parent(walker, kind);
}

static bool optional_cents(const viva_parse_reader *reader, jpull_kind_t kind, int64_t *cents) {
    if (kind != JP_NULL) return viva_parse_value_cents(reader, kind, cents);
    *cents = 0;
    return true;
}

static void take_terminal(viva_parse_walker *walker, jpull_kind_t kind) {
    uint64_t value = 0;
    if (kind != JP_NULL && !viva_parse_value_u64(&walker->reader, kind, UINT32_MAX, &value)) walker->sale.bad = true;
    walker->sale.sale.terminal = (uint32_t)value;
}

static void take_numbers(viva_parse_walker *walker, uint8_t key, jpull_kind_t kind) {
    viva_parse_sale_row *row = &walker->sale;
    const viva_parse_reader *reader = &walker->reader;
    uint64_t value = 0;
    if (key == SALE_AMOUNT) row->amount_ok = viva_parse_value_cents(reader, kind, &row->amount);
    if (key == SALE_TIP && !optional_cents(reader, kind, &row->tip)) row->bad = true;
    if (key == SALE_COMMISSION && !optional_cents(reader, kind, &row->commission)) row->bad = true;
    if (key == SALE_TERMINAL) take_terminal(walker, kind);
    if (key == SALE_CURRENCY) {
        row->currency_ok =
            viva_parse_value_u64(reader, kind, UINT32_MAX, &value) && value == VIVA_PARSE_CURRENCY_EUR;
    }
}

static void sale_start(viva_parse_walker *walker) {
    memset(&walker->sale, 0, sizeof walker->sale);
}

static int sale_field(viva_parse_walker *walker, uint8_t key, jpull_kind_t kind) {
    if (key == SALE_TYPE) return take_type(walker, kind);
    if (key == SALE_INS_DATE) take_time(walker, kind);
    take_texts(walker, key, kind);
    take_numbers(walker, key, kind);
    return VIVA_PARSE_TAKE_SKIP;
}

static int64_t magnitude(int64_t value) {
    return value < 0 ? -value : value;
}

static bool amounts_ok(const viva_parse_sale_row *row) {
    if (magnitude(row->amount) > BANK_SALE_MAX_CENTS) return false;
    if (row->tip < 0 || row->tip > magnitude(row->amount)) return false;
    return row->commission >= 0 && row->commission <= BANK_SALE_MAX_CENTS;
}

static bool row_ok(const viva_parse_sale_row *row, bool repeated) {
    if (repeated || row->bad || !row->id_ok || !row->time_ok || !row->status_ok) return false;
    return row->type_ok && row->amount_ok && row->currency_ok && amounts_ok(row);
}

static bool till(const viva_parse_config *config, uint32_t terminal) {
    uint8_t count = config->terminal_count < VIVA_PARSE_TERMINALS_MAX ? config->terminal_count
                                                                     : (uint8_t)VIVA_PARSE_TERMINALS_MAX;
    if (count == 0) return true;
    for (uint8_t place = 0; place < count; place++) {
        if (config->terminals[place] == terminal) return true;
    }
    return false;
}

static void sale_end(viva_parse_walker *walker, bool repeated) {
    viva_parse_sale_row *row = &walker->sale;
    if (!row_ok(row, repeated)) {
        viva_parse_count_skip(walker);
        return;
    }
    row->sale.amount_cents = (int32_t)row->amount;
    row->sale.tip_cents = (int32_t)row->tip;
    row->sale.commission_cents = (int32_t)row->commission;
    if (till(walker->config, row->sale.terminal)) row->sale.flags |= BANK_SALE_TILL;
    if (!viva_parse_emitted(walker, !walker->failed && viva_parse_emit_bank_cardpay_put_sale(walker->out, &row->sale))) {
        return;
    }
    viva_parse_count_put(walker, 1);
    if (row->sale.ins_utc > walker->done.newest_utc) walker->done.newest_utc = row->sale.ins_utc;
}

static const viva_parse_rows sale_rows = {sale_keys, SALE_KEYS, sale_start, sale_field, sale_end};

static bool put_mark(viva_parse_walker *walker, int64_t up_to_utc, uint8_t flag) {
    bank_cardpay_mark mark = {.up_to_utc = up_to_utc};
    bool emitted = !walker->failed && viva_parse_emit_bank_cardpay_put_taken_up_to(walker->out, &mark);
    if (!viva_parse_emitted(walker, emitted)) return false;
    walker->done.flags |= flag;
    return true;
}

int viva_parse_sales(viva_parse_walker *walker, const viva_parse_job *job) {
    int read;
    bool from_config = job->first && walker->arg.from_utc == 0 && walker->done.from_utc > 0;
    if (from_config && !put_mark(walker, walker->done.from_utc, VIVA_DONE_STARTED_FROM_CONFIG)) return VIVA_PARSE_FAILED;
    read = viva_parse_rows_read(walker, &sale_rows);
    if (read != VIVA_PARSE_ENDED) return read;
    if ((walker->arg.flags & VIVA_ARG_LAST_WINDOW) == 0 || walker->arg.mark_utc <= 0) return read;
    return put_mark(walker, walker->arg.mark_utc, VIVA_DONE_MARKED) ? read : VIVA_PARSE_FAILED;
}
