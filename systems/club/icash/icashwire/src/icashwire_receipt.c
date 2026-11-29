#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/icash/icashwire/src/icashwire_internal.h"

enum { OP_KEYS = 8, K_PAYMENTS = OP_KEYS, K_LINES, K_COUNT };

enum { P_TYPE, P_SUM, P_COUNT };

enum { L_STATUS, L_INVENTORY, L_QUANTITY, L_PRICE, L_COUNT };

static const int64_t units5_bound = 1000000000;
static const int64_t units10_per_cent = 100000000;
static const int64_t tip_bound = 1000000000000000;

typedef struct {
    icash_op_row_t base;
    int64_t cash;
    int64_t card;
    int64_t other;
    int64_t tip;
    bool bad;
} receipt_row_t;

typedef struct {
    uint32_t type;
    int64_t sum;
    bool type_ok;
    bool sum_ok;
} payment_t;

typedef struct {
    int64_t quantity5;
    int64_t price5;
    bool normal;
    bool tip;
    bool quantity_ok;
    bool price_ok;
} line_t;

typedef struct {
    void *item;
    size_t bytes;
    const icash_fields_t *fields;
    void (*apply)(icash_walk_t *walk, receipt_row_t *row, const void *item, bool repeated);
} entries_t;

static const char *const receipt_keys[K_COUNT] = {
    "OperationID", "OperationStatus", "OperationType", "OperationCompleteDate", "OperationPosCompleteDate",
    "OperationCreateDate", "OperationCashRegisterID", "OperationPayedSum", "OperationPayments", "OperationSaleItems",
};

static const char *const payment_keys[P_COUNT] = {"PaymentPayTypeID", "PaymentSum"};

static const char *const line_keys[L_COUNT] = {
    "OperationSaleItemStatus", "SaleItemInventoryID", "OperationSaleItemPMUQuantity", "OperationSaleItemPrice"};

static bool held(const uint32_t *ids, uint8_t count, uint32_t value) {
    uint8_t index;
    for (index = 0; index < count && index < ICASH_MAP_IDS; index++) {
        if (ids[index] == value) return true;
    }
    return false;
}

static icash_take_t payment_field(icash_walk_t *walk, void *item, uint8_t key, jpull_kind_t kind) {
    payment_t *payment = item;
    if (key == P_TYPE) payment->type_ok = icash_value_u32(&walk->reader, kind, false, &payment->type);
    if (key == P_SUM) payment->sum_ok = icash_value_cents(&walk->reader, kind, &payment->sum);
    return ICASH_TAKE_SKIP;
}

static bool tip_inventory(const icash_map_t *map, core_str_t text) {
    uint8_t index;
    for (index = 0; index < map->n_tip && index < ICASH_TIP_ITEMS; index++) {
        size_t len = map->tip_len[index] < ICASH_TIP_BYTES ? map->tip_len[index] : ICASH_TIP_BYTES;
        core_str_t tip = {map->tip[index], len};
        if (core_str_eq(text, tip)) return true;
    }
    return false;
}

static bool units_of(const icash_reader_t *reader, jpull_kind_t kind, int64_t *units) {
    if ((kind != JP_NUMBER && kind != JP_STRING) || reader->tok.overlong) return false;
    return icash_units5(reader->tok.text, units);
}

static icash_take_t line_field(icash_walk_t *walk, void *item, uint8_t key, jpull_kind_t kind) {
    line_t *line = item;
    core_str_t text;
    bool text_ok = icash_value_string(&walk->reader, kind, &text);
    if (key == L_STATUS) line->normal = text_ok && icash_text_is(text, "NORMAL");
    if (key == L_INVENTORY) line->tip = text_ok && tip_inventory(&walk->session->map, text);
    if (key == L_QUANTITY) line->quantity_ok = units_of(&walk->reader, kind, &line->quantity5);
    if (key == L_PRICE) line->price_ok = units_of(&walk->reader, kind, &line->price5);
    return ICASH_TAKE_SKIP;
}

static const icash_fields_t payment_fields = {payment_keys, P_COUNT, payment_field};

static const icash_fields_t line_fields = {line_keys, L_COUNT, line_field};

static void apply_payment(icash_walk_t *walk, receipt_row_t *row, const void *item, bool repeated) {
    const payment_t *payment = item;
    const icash_map_t *map = &walk->session->map;
    int64_t sum = payment->sum < 0 ? -payment->sum : payment->sum;
    if (repeated || !payment->sum_ok) {
        row->bad = true;
        return;
    }
    if (payment->type_ok && held(map->cash, map->n_cash, payment->type)) {
        row->cash = icash_add_capped(row->cash, sum);
    } else if (payment->type_ok && held(map->card, map->n_card, payment->type)) {
        row->card = icash_add_capped(row->card, sum);
    } else {
        row->other = icash_add_capped(row->other, sum);
    }
}

static int64_t line_cents(const line_t *line) {
    int64_t product = line->quantity5 * line->price5;
    int64_t magnitude = product < 0 ? -product : product;
    int64_t cents = magnitude / units10_per_cent;
    if ((magnitude % units10_per_cent) * 2 >= units10_per_cent) cents++;
    return product < 0 ? -cents : cents;
}

static bool within(int64_t value, int64_t bound) {
    return value <= bound && value >= -bound;
}

static void apply_line(icash_walk_t *walk, receipt_row_t *row, const void *item, bool repeated) {
    const line_t *line = item;
    (void)walk;
    if (!line->normal || !line->tip) return;
    if (repeated || !line->quantity_ok || !line->price_ok || !within(line->quantity5, units5_bound) ||
        !within(line->price5, units5_bound)) {
        row->bad = true;
        return;
    }
    row->tip += line_cents(line);
    if (!within(row->tip, tip_bound)) row->tip = row->tip < 0 ? -tip_bound : tip_bound;
}

static icash_take_t walk_entries(icash_walk_t *walk, receipt_row_t *row, const entries_t *entries, jpull_kind_t kind) {
    if (kind == JP_NULL) return ICASH_TAKE_SKIP;
    if (kind != JP_BEGIN_ARR) {
        row->bad = true;
        return ICASH_TAKE_SKIP;
    }
    for (;;) {
        bool repeated = false;
        kind = icash_reader_next(&walk->reader);
        if (kind == JP_END_ARR) return ICASH_TAKE_DONE;
        if (kind != JP_BEGIN_OBJ) {
            row->bad = true;
            if (!icash_reader_skip(&walk->reader, kind)) return ICASH_TAKE_FAIL;
            continue;
        }
        memset(entries->item, 0, entries->bytes);
        if (!icash_walk_object(walk, entries->item, entries->fields, &repeated)) return ICASH_TAKE_FAIL;
        entries->apply(walk, row, entries->item, repeated);
    }
}

static icash_take_t receipt_field(icash_walk_t *walk, void *row_bytes, uint8_t key, jpull_kind_t kind) {
    receipt_row_t *row = row_bytes;
    payment_t payment;
    line_t line;
    entries_t payments = {&payment, sizeof payment, &payment_fields, apply_payment};
    entries_t lines = {&line, sizeof line, &line_fields, apply_line};
    if (key < OP_KEYS) return icash_op_field(walk, &row->base, key, kind);
    return walk_entries(walk, row, key == K_PAYMENTS ? &payments : &lines, kind);
}

static bool receipt_object(icash_walk_t *walk, receipt_row_t *row, bool *repeated) {
    uint32_t seen = 0;
    for (;;) {
        jpull_kind_t kind = icash_reader_next(&walk->reader);
        uint8_t key;
        icash_take_t take = ICASH_TAKE_SKIP;
        if (kind == JP_END_OBJ) return true;
        if (kind != JP_KEY) return false;
        key = icash_key_index(&walk->reader.tok, receipt_keys, K_COUNT);
        if (key < K_COUNT && (seen & (1u << key)) != 0) *repeated = true;
        if (key < K_COUNT) seen |= 1u << key;
        kind = icash_reader_next(&walk->reader);
        if (key < K_COUNT) take = receipt_field(walk, row, key, kind);
        if (take == ICASH_TAKE_FAIL) return false;
        if (take == ICASH_TAKE_SKIP && !icash_reader_skip(&walk->reader, kind)) return false;
    }
}

static uint8_t sales_status_of(uint8_t row_status) {
    if (row_status == ICASH_ROW_STATUS_NORMAL) return SALES_STATUS_COMPLETE;
    if (row_status == ICASH_ROW_STATUS_POS_OPEN || row_status == ICASH_ROW_STATUS_TEMP) return SALES_STATUS_OPEN;
    if (row_status == ICASH_ROW_STATUS_DELETED) return SALES_STATUS_VOID;
    return 0;
}

static bool night_time(const icash_op_row_t *base, uint8_t status, int64_t *utc) {
    if (status == SALES_STATUS_COMPLETE) {
        *utc = base->complete_utc;
        return base->complete_ok;
    }
    *utc = base->pos_complete_ok ? base->pos_complete_utc : base->complete_ok ? base->complete_utc : base->create_utc;
    return base->pos_complete_ok || base->complete_ok || base->create_ok;
}

static int32_t tip_of(const receipt_row_t *row) {
    int64_t tip = row->tip < 0 ? -row->tip : row->tip;
    int64_t payments = row->cash + row->card + row->other;
    return icash_clamp_i32(tip < payments ? tip : payments);
}

static bool fill_receipt(const icash_walk_t *walk, const receipt_row_t *row, bool repeated, sales_receipt_t *out) {
    uint8_t status = sales_status_of(row->base.status);
    int64_t night_utc;
    if (repeated || row->bad || row->base.bad || !row->base.receipt_ok) return false;
    if (row->base.receipt != walk->arg.id) return false;
    if (status == 0 || !icash_row_kind_ok(&row->base) || !night_time(&row->base, status, &night_utc)) return false;
    memset(out, 0, sizeof *out);
    out->receipt = row->base.receipt;
    out->night = eutime_night(night_utc, CLUB_UTC_OFFSET_S);
    out->complete_utc = status == SALES_STATUS_COMPLETE ? night_utc : 0;
    out->cash_cents = icash_clamp_i32(row->cash);
    out->card_cents = icash_clamp_i32(row->card);
    out->other_cents = icash_clamp_i32(row->other);
    out->tip_cents = tip_of(row);
    out->reg = icash_register_of(&walk->session->map, &row->base);
    out->status = status;
    out->kind = row->base.kind;
    return true;
}

bool icash_parse_receipt(icash_walk_t *walk, bool data_is_object) {
    receipt_row_t row;
    sales_receipt_t receipt;
    jpull_kind_t kind;
    bool repeated = false;
    walk->done.status = ICASH_FETCHED_SKIPPED;
    walk->done.skipped = 1;
    if (!data_is_object) return true;
    if (!icash_walk_to_data(walk, &kind) || kind != JP_BEGIN_OBJ) return false;
    memset(&row, 0, sizeof row);
    if (!receipt_object(walk, &row, &repeated)) return false;
    if (!fill_receipt(walk, &row, repeated, &receipt)) return true;
    if (!icash_issue(walk, SALES_PUT_RECEIPT, &receipt, sizeof receipt)) return false;
    walk->done.skipped = 0;
    walk->done.put = 1;
    walk->done.status = receipt.status;
    return true;
}
