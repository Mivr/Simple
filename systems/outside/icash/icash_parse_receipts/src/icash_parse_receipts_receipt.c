#include <string.h>

#include "systems/outside/icash/icash_parse_receipts/src/icash_parse_receipts_part.h"

enum { KEY_PAYMENTS = RECEIPTS_OP_KEYS, KEY_LINES, RECEIPT_KEYS };

enum { PAYMENT_TYPE, PAYMENT_SUM, PAYMENT_KEYS };

enum { LINE_STATUS, LINE_INVENTORY, LINE_QUANTITY, LINE_PRICE, LINE_KEYS };

static const int64_t units_bound = 1000000000;
static const int64_t units_per_cent = 100000000;
static const int64_t tip_bound = 1000000000000000;

static const char *const receipt_keys[RECEIPT_KEYS] = {
    "OperationID", "OperationStatus", "OperationType", "OperationCompleteDate", "OperationPosCompleteDate",
    "OperationCreateDate", "OperationCashRegisterID", "OperationPayedSum", "OperationPayments", "OperationSaleItems",
};

static const char *const payment_keys[PAYMENT_KEYS] = {"PaymentPayTypeID", "PaymentSum"};

static const char *const line_keys[LINE_KEYS] = {
    "OperationSaleItemStatus", "SaleItemInventoryID", "OperationSaleItemPMUQuantity", "OperationSaleItemPrice"};

static uint8_t payment_field(receipts_run *run, uint8_t key, jpull_kind_t kind) {
    receipts_payment *payment = &run->payment;
    if (key == PAYMENT_TYPE) payment->type_ok = icash_parse_receipts_value_u32(&run->reader, kind, false, &payment->type);
    if (key == PAYMENT_SUM) payment->sum_ok = icash_parse_receipts_value_cents(&run->reader, kind, &payment->sum);
    return RECEIPTS_TAKE_SKIP;
}

static bool tip_item(const icash_parse_receipts_tills *tills, core_str_t text) {
    uint8_t bound = tills->tip_count < ICASH_PARSE_RECEIPTS_TIP_ITEMS ? tills->tip_count : ICASH_PARSE_RECEIPTS_TIP_ITEMS;
    for (uint8_t index = 0; index < bound; index++) {
        uint8_t bytes = tills->tip_bytes[index];
        core_str_t tip = {tills->tip[index], bytes < ICASH_PARSE_RECEIPTS_TIP_BYTES ? bytes : ICASH_PARSE_RECEIPTS_TIP_BYTES};
        if (core_str_eq(text, tip)) return true;
    }
    return false;
}

static bool units_of(const receipts_reader *reader, jpull_kind_t kind, int64_t *units) {
    if ((kind != JP_NUMBER && kind != JP_STRING) || reader->token.overlong) return false;
    return icash_parse_receipts_units(reader->token.text, units);
}

static uint8_t line_field(receipts_run *run, uint8_t key, jpull_kind_t kind) {
    receipts_line *line = &run->line;
    core_str_t text;
    bool text_ok = icash_parse_receipts_value_string(&run->reader, kind, &text);
    if (key == LINE_STATUS) line->normal = text_ok && icash_parse_receipts_text_is(text, "NORMAL");
    if (key == LINE_INVENTORY) line->tip = text_ok && tip_item(run->tills, text);
    if (key == LINE_QUANTITY) line->quantity_ok = units_of(&run->reader, kind, &line->quantity);
    if (key == LINE_PRICE) line->price_ok = units_of(&run->reader, kind, &line->price);
    return RECEIPTS_TAKE_SKIP;
}

static const receipts_fields payment_fields = {payment_keys, PAYMENT_KEYS, payment_field};

static const receipts_fields line_fields = {line_keys, LINE_KEYS, line_field};

static int64_t add_capped(int64_t sum, int64_t value) {
    int64_t total = sum + value;
    return total > INT32_MAX ? INT32_MAX : total;
}

static void apply_payment(receipts_run *run, bool repeated) {
    const receipts_payment *payment = &run->payment;
    const icash_parse_receipts_tills *tills = run->tills;
    receipts_receipt_row *row = &run->row;
    int64_t sum = payment->sum < 0 ? -payment->sum : payment->sum;
    if (repeated || !payment->sum_ok) {
        row->bad = true;
    } else if (payment->type_ok && icash_parse_receipts_pay_type_in(tills->cash, tills->cash_count, payment->type)) {
        row->cash = add_capped(row->cash, sum);
    } else if (payment->type_ok && icash_parse_receipts_pay_type_in(tills->card, tills->card_count, payment->type)) {
        row->card = add_capped(row->card, sum);
    } else {
        row->other = add_capped(row->other, sum);
    }
}

static bool within(int64_t value, int64_t bound) {
    return value <= bound && value >= -bound;
}

static int64_t line_cents(const receipts_line *line) {
    int64_t product = line->quantity * line->price;
    int64_t magnitude = product < 0 ? -product : product;
    int64_t cents = magnitude / units_per_cent;
    if ((magnitude % units_per_cent) * 2 >= units_per_cent) cents++;
    return product < 0 ? -cents : cents;
}

static void apply_line(receipts_run *run, bool repeated) {
    const receipts_line *line = &run->line;
    receipts_receipt_row *row = &run->row;
    if (!line->normal || !line->tip) return;
    if (repeated || !line->quantity_ok || !line->price_ok || !within(line->quantity, units_bound) ||
        !within(line->price, units_bound)) {
        row->bad = true;
        return;
    }
    row->tip += line_cents(line);
    if (!within(row->tip, tip_bound)) row->tip = row->tip < 0 ? -tip_bound : tip_bound;
}

static bool entry(receipts_run *run, jpull_kind_t kind, bool payments) {
    bool repeated = false;
    if (kind != JP_BEGIN_OBJ) {
        run->row.bad = true;
        return icash_parse_receipts_reader_skip(&run->reader, kind);
    }
    memset(&run->payment, 0, sizeof run->payment);
    memset(&run->line, 0, sizeof run->line);
    if (!icash_parse_receipts_members(run, payments ? &payment_fields : &line_fields, &repeated)) return false;
    if (payments) apply_payment(run, repeated);
    else apply_line(run, repeated);
    return true;
}

static uint8_t entries(receipts_run *run, jpull_kind_t kind, bool payments) {
    if (kind == JP_NULL) return RECEIPTS_TAKE_SKIP;
    if (kind != JP_BEGIN_ARR) {
        run->row.bad = true;
        return RECEIPTS_TAKE_SKIP;
    }
    for (;;) {
        kind = icash_parse_receipts_reader_next(&run->reader);
        if (kind == JP_END_ARR) return RECEIPTS_TAKE_DONE;
        if (!entry(run, kind, payments)) return RECEIPTS_TAKE_FAIL;
    }
}

static uint8_t receipt_field(receipts_run *run, uint8_t key, jpull_kind_t kind) {
    if (key < RECEIPTS_OP_KEYS) return icash_parse_receipts_op_field(run, key, kind);
    return entries(run, kind, key == KEY_PAYMENTS);
}

static uint8_t receipt_key(const receipts_run *run, uint32_t *seen, bool *repeated) {
    uint8_t key = icash_parse_receipts_key_index(&run->reader.token, receipt_keys, RECEIPT_KEYS);
    if (key >= RECEIPT_KEYS) return key;
    if ((*seen & (1u << key)) != 0) *repeated = true;
    *seen |= 1u << key;
    return key;
}

static bool receipt_object(receipts_run *run, bool *repeated) {
    uint32_t seen = 0;
    for (;;) {
        jpull_kind_t kind = icash_parse_receipts_reader_next(&run->reader);
        uint8_t key, take = RECEIPTS_TAKE_SKIP;
        if (kind == JP_END_OBJ) return true;
        if (kind != JP_KEY) return false;
        key = receipt_key(run, &seen, repeated);
        kind = icash_parse_receipts_reader_next(&run->reader);
        if (key < RECEIPT_KEYS) take = receipt_field(run, key, kind);
        if (take == RECEIPTS_TAKE_FAIL) return false;
        if (take == RECEIPTS_TAKE_SKIP && !icash_parse_receipts_reader_skip(&run->reader, kind)) return false;
    }
}

static uint8_t sales_status_of(uint8_t row_status) {
    if (row_status == RECEIPTS_ROW_NORMAL) return MONEY_RECEIPT_COMPLETE;
    if (row_status == RECEIPTS_ROW_POS_OPEN || row_status == RECEIPTS_ROW_TEMP) return MONEY_RECEIPT_OPEN;
    if (row_status == RECEIPTS_ROW_DELETED) return MONEY_RECEIPT_VOID;
    return 0;
}

static bool night_time(const receipts_op_row *base, uint8_t status, int64_t *utc) {
    if (status == MONEY_RECEIPT_COMPLETE) {
        *utc = base->complete_utc;
        return base->complete_ok;
    }
    *utc = base->pos_complete_ok ? base->pos_complete_utc : base->complete_ok ? base->complete_utc : base->create_utc;
    return base->pos_complete_ok || base->complete_ok || base->create_ok;
}

static int32_t tip_of(const receipts_receipt_row *row) {
    int64_t tip = row->tip < 0 ? -row->tip : row->tip;
    int64_t payments = row->cash + row->card + row->other;
    return icash_parse_receipts_clamp(tip < payments ? tip : payments);
}

static bool row_kept(const receipts_run *run, bool repeated) {
    const receipts_receipt_row *row = &run->row;
    if (repeated || row->bad || row->base.bad || !row->base.receipt_ok) return false;
    return row->base.receipt == run->arg.item_id && icash_parse_receipts_kind_ok(&row->base);
}

static bool fill_receipt(const receipts_run *run, bool repeated, money_sales_receipt *receipt) {
    const receipts_receipt_row *row = &run->row;
    uint8_t status = sales_status_of(row->base.status);
    int64_t night_utc;
    if (!row_kept(run, repeated) || status == 0 || !night_time(&row->base, status, &night_utc)) return false;
    memset(receipt, 0, sizeof *receipt);
    receipt->receipt = row->base.receipt;
    receipt->night = icash_parse_receipts_night(night_utc);
    receipt->complete_utc = status == MONEY_RECEIPT_COMPLETE ? night_utc : 0;
    receipt->cash_cents = icash_parse_receipts_clamp(row->cash);
    receipt->card_cents = icash_parse_receipts_clamp(row->card);
    receipt->other_cents = icash_parse_receipts_clamp(row->other);
    receipt->tip_cents = tip_of(row);
    receipt->reg = icash_parse_receipts_register_of(run->tills, &row->base);
    receipt->status = status;
    receipt->kind = row->base.kind;
    return true;
}

uint8_t icash_parse_receipts_receipt(receipts_run *run) {
    money_sales_receipt receipt;
    jpull_kind_t kind;
    bool repeated = false;
    run->done.status = 0;
    run->done.skipped = 1;
    if (run->survey.data != RECEIPTS_SHAPE_OBJECT) return RECEIPTS_SLICE_DONE;
    if (!icash_parse_receipts_to_data(&run->reader, &kind) || kind != JP_BEGIN_OBJ) return RECEIPTS_SLICE_MALFORMED;
    memset(&run->row, 0, sizeof run->row);
    if (!receipt_object(run, &repeated)) return RECEIPTS_SLICE_MALFORMED;
    if (!fill_receipt(run, repeated, &receipt)) return RECEIPTS_SLICE_DONE;
    if (!icash_parse_receipts_issue(run, RECEIPTS_KIND_PUT_RECEIPT, &receipt)) return RECEIPTS_SLICE_MALFORMED;
    run->done.skipped = 0;
    run->done.put = 1;
    run->done.status = receipt.status;
    return RECEIPTS_SLICE_DONE;
}
