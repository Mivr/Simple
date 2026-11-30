#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/viva/vivawire/src/vivawire_internal.h"

enum {
    SALE_ID,
    SALE_INS_DATE,
    SALE_STATUS,
    SALE_TYPE,
    SALE_AMOUNT,
    SALE_TIP,
    SALE_COMMISSION,
    SALE_TERMINAL,
    SALE_PARENT,
    SALE_CURRENCY,
    SALE_KEYS
};

enum { TYPE_ID, TYPE_KEYS, TYPE_ID_MAX = 255 };

typedef struct {
    cardpay_sale_t sale;
    int64_t amount;
    int64_t tip;
    int64_t commission;
    bool id_ok;
    bool time_ok;
    bool status_ok;
    bool type_ok;
    bool amount_ok;
    bool currency_ok;
    bool bad;
} viva_sale_row_t;

static const char *const sale_keys[SALE_KEYS] = {
    "TransactionId", "InsDate",          "StatusId", "TransactionType", "Amount",
    "TipAmount",     "Commission",       "SourceTerminalId", "ParentId", "CurrencyCode",
};

static const char *const type_keys[TYPE_KEYS] = {"TransactionTypeId"};

static viva_take_t type_field(viva_walk_t *walk, void *row, uint8_t key, jpull_kind_t kind) {
    viva_sale_row_t *sale = row;
    uint64_t value;
    if (key == TYPE_ID && viva_value_u64(&walk->reader, kind, TYPE_ID_MAX, &value)) {
        sale->sale.type = (uint8_t)value;
        sale->type_ok = true;
    }
    return VIVA_TAKE_SKIP;
}

static void type_end(viva_walk_t *walk, void *row, bool repeated) {
    (void)walk;
    (void)row;
    (void)repeated;
}

static const viva_rows_t type_rows = {type_keys, TYPE_KEYS, type_field, type_end, 0};

static viva_take_t take_type(viva_walk_t *walk, viva_sale_row_t *row, jpull_kind_t kind) {
    bool repeated = false;
    if (kind != JP_BEGIN_OBJ) return VIVA_TAKE_SKIP;
    if (!viva_walk_object(walk, row, &type_rows, &repeated)) return VIVA_TAKE_FAIL;
    if (repeated) row->bad = true;
    return VIVA_TAKE_DONE;
}

static void take_time(viva_walk_t *walk, viva_sale_row_t *row, jpull_kind_t kind) {
    core_str_t text;
    int64_t utc;
    int32_t night;
    if (!viva_value_string(&walk->reader, kind, &text) || !viva_time_utc(text, &utc)) return;
    night = eutime_night(utc, CLUB_UTC_OFFSET_S);
    if (night < CARDPAY_NIGHT_MIN || night > CARDPAY_NIGHT_MAX) return;
    row->sale.ins_utc = utc;
    row->sale.night = night;
    row->time_ok = true;
}

static void take_text_fields(viva_walk_t *walk, viva_sale_row_t *row, uint8_t key, jpull_kind_t kind) {
    core_str_t text;
    uint8_t parent[CLUB_ID_BYTES];
    if (key == SALE_ID) row->id_ok = viva_value_string(&walk->reader, kind, &text) && viva_uuid(text, row->sale.sale_id);
    if (key == SALE_STATUS && viva_value_string(&walk->reader, kind, &text)) {
        row->sale.status = viva_status_code(text);
        row->status_ok = row->sale.status != 0;
    }
    if (key == SALE_PARENT && kind != JP_NULL) {
        if (viva_value_string(&walk->reader, kind, &text) && viva_uuid(text, parent)) {
            row->sale.flags |= CARDPAY_FLAG_HAS_PARENT;
        } else {
            row->bad = true;
        }
    }
}

static bool optional_cents(const viva_reader_t *reader, jpull_kind_t kind, int64_t *cents) {
    if (kind != JP_NULL) return viva_value_cents(reader, kind, cents);
    *cents = 0;
    return true;
}

static void take_number_fields(viva_walk_t *walk, viva_sale_row_t *row, uint8_t key, jpull_kind_t kind) {
    uint64_t value = 0;
    if (key == SALE_AMOUNT) row->amount_ok = viva_value_cents(&walk->reader, kind, &row->amount);
    if (key == SALE_TIP && !optional_cents(&walk->reader, kind, &row->tip)) row->bad = true;
    if (key == SALE_COMMISSION && !optional_cents(&walk->reader, kind, &row->commission)) row->bad = true;
    if (key == SALE_TERMINAL) {
        if (kind != JP_NULL && !viva_value_u64(&walk->reader, kind, UINT32_MAX, &value)) row->bad = true;
        row->sale.terminal = (uint32_t)value;
    }
    if (key == SALE_CURRENCY) {
        row->currency_ok = viva_value_u64(&walk->reader, kind, UINT32_MAX, &value) && value == VIVA_CURRENCY_EUR;
    }
}

static viva_take_t sale_field(viva_walk_t *walk, void *row, uint8_t key, jpull_kind_t kind) {
    viva_sale_row_t *sale = row;
    if (key == SALE_TYPE) return take_type(walk, sale, kind);
    if (key == SALE_INS_DATE) take_time(walk, sale, kind);
    take_text_fields(walk, sale, key, kind);
    take_number_fields(walk, sale, key, kind);
    return VIVA_TAKE_SKIP;
}

static int64_t magnitude(int64_t value) {
    return value < 0 ? -value : value;
}

static bool amounts_ok(const viva_sale_row_t *row) {
    if (magnitude(row->amount) > CARDPAY_SALE_MAX_CENTS) return false;
    if (row->tip < 0 || row->tip > magnitude(row->amount)) return false;
    return row->commission >= 0 && row->commission <= CARDPAY_SALE_MAX_CENTS;
}

static bool row_ok(const viva_sale_row_t *row, bool repeated) {
    if (repeated || row->bad || !row->id_ok || !row->time_ok || !row->status_ok) return false;
    return row->type_ok && row->amount_ok && row->currency_ok && amounts_ok(row);
}

static bool till(const viva_session_t *session, uint32_t terminal) {
    uint8_t count = session->n_terminals < VIVA_TERMINALS_MAX ? session->n_terminals : VIVA_TERMINALS_MAX;
    uint8_t index;
    if (count == 0) return true;
    for (index = 0; index < count; index++) {
        if (session->terminals[index] == terminal) return true;
    }
    return false;
}

static void sale_end(viva_walk_t *walk, void *row, bool repeated) {
    viva_sale_row_t *sale = row;
    if (!row_ok(sale, repeated)) {
        viva_count_skip(walk);
        return;
    }
    sale->sale.amount_cents = (int32_t)sale->amount;
    sale->sale.tip_cents = (int32_t)sale->tip;
    sale->sale.commission_cents = (int32_t)sale->commission;
    if (till(walk->session, sale->sale.terminal)) sale->sale.flags |= CARDPAY_FLAG_TILL;
    if (!viva_issue(walk, CARDPAY_PUT_SALE, &sale->sale, sizeof sale->sale)) return;
    walk->done.put++;
    if (sale->sale.ins_utc > walk->done.newest_utc) walk->done.newest_utc = sale->sale.ins_utc;
}

static const viva_rows_t sale_rows = {sale_keys, SALE_KEYS, sale_field, sale_end, sizeof(viva_sale_row_t)};

static bool issue_mark(viva_walk_t *walk, int64_t up_to_utc, uint8_t flag) {
    cardpay_taken_up_to_t mark;
    memset(&mark, 0, sizeof mark);
    mark.up_to_utc = up_to_utc;
    if (!viva_issue(walk, CARDPAY_PUT_TAKEN_UP_TO, &mark, sizeof mark)) return false;
    walk->done.flags |= flag;
    return true;
}

bool viva_parse_sales(viva_walk_t *walk) {
    viva_sale_row_t *row = viva_walk_alloc(walk, sizeof *row);
    int64_t start = walk->session->window_from_utc;
    jpull_kind_t kind;
    if (row == NULL || viva_reader_next(&walk->reader) != JP_BEGIN_OBJ) return false;
    if (!viva_walk_to_key(walk, "Transactions", &kind) || kind != JP_BEGIN_ARR) return false;
    if (walk->arg.from_utc == 0 && start > 0 && !issue_mark(walk, start, VIVA_DONE_STARTED_FROM_CONFIG)) return false;
    if (!viva_walk_array(walk, row, &sale_rows)) return false;
    if ((walk->arg.flags & VIVA_ARG_LAST_WINDOW) == 0 || walk->arg.mark_utc <= 0) return true;
    return issue_mark(walk, walk->arg.mark_utc, VIVA_DONE_MARKED);
}
