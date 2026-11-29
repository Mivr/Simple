#include "lib/fmt/eutime/eutime.h"
#include "systems/club/money/sales/src/sales_internal.h"

const ev_type_t *sales_row(uint16_t id) {
    size_t row;
    for (row = 0; row < sales_n_types; row++) {
        if (sales_types[row].id == id) return &sales_types[row];
    }
    return NULL;
}

bool sales_night_in_range(int32_t night) {
    return night >= SALES_NIGHT_MIN && night <= SALES_NIGHT_MAX;
}

void sales_normalise(sales_receipt_t *receipt) {
    if (receipt->status != SALES_STATUS_VOID) return;
    receipt->cash_cents = 0;
    receipt->card_cents = 0;
    receipt->other_cents = 0;
    receipt->tip_cents = 0;
}

static bool bytes_are_zero(const uint8_t *bytes, size_t count) {
    size_t at;
    for (at = 0; at < count; at++) {
        if (bytes[at] != 0) return false;
    }
    return true;
}

static bool receipt_fields_ok(const sales_receipt_t *receipt) {
    return receipt->receipt != 0 && receipt->reg >= SALES_REG_DOOR && receipt->reg <= SALES_REG_OTHER &&
           receipt->status >= SALES_STATUS_OPEN && receipt->status <= SALES_STATUS_VOID &&
           receipt->kind >= SALES_KIND_SALE && receipt->kind <= SALES_KIND_REFUND &&
           bytes_are_zero(receipt->reserved, sizeof receipt->reserved);
}

static bool receipt_night_ok(const sales_receipt_t *receipt) {
    if (!sales_night_in_range(receipt->night) || receipt->complete_utc < 0) return false;
    if (receipt->status != SALES_STATUS_COMPLETE) return true;
    return receipt->complete_utc > 0 && eutime_night(receipt->complete_utc, CLUB_UTC_OFFSET_S) == receipt->night;
}

static bool receipt_amount_ok(int32_t cents) {
    return cents >= 0 && cents <= SALES_RECEIPT_MAX_CENTS;
}

static bool receipt_amounts_ok(const sales_receipt_t *receipt) {
    int64_t payments = (int64_t)receipt->cash_cents + receipt->card_cents + receipt->other_cents;
    return receipt_amount_ok(receipt->cash_cents) && receipt_amount_ok(receipt->card_cents) &&
           receipt_amount_ok(receipt->other_cents) && receipt_amount_ok(receipt->tip_cents) &&
           receipt->tip_cents <= payments;
}

uint8_t sales_receipt_problem(const sales_receipt_t *receipt) {
    if (!receipt_fields_ok(receipt)) return SALES_REJECT_BAD_FIELD;
    if (!receipt_night_ok(receipt)) return SALES_REJECT_BAD_NIGHT;
    if (!receipt_amounts_ok(receipt)) return SALES_REJECT_BAD_AMOUNT;
    return SALES_VALID;
}

static bool night_amount_ok(int64_t cents) {
    return cents >= 0 && cents <= SALES_NIGHT_MAX_CENTS;
}

uint8_t sales_totals_problem(const sales_night_totals_t *totals) {
    if (totals->reserved != 0) return SALES_REJECT_BAD_FIELD;
    if (!sales_night_in_range(totals->night)) return SALES_REJECT_BAD_NIGHT;
    if (!night_amount_ok(totals->bar_cents) || !night_amount_ok(totals->door_cents)) return SALES_REJECT_BAD_AMOUNT;
    return SALES_VALID;
}

uint8_t sales_mark_problem(const sales_taken_up_to_t *mark) {
    int64_t last_end = eutime_night_start_utc(SALES_NIGHT_MAX + 1, CLUB_UTC_OFFSET_S);
    if (mark->up_to_utc <= 0 || mark->up_to_utc >= last_end) return SALES_REJECT_BAD_TIME;
    return SALES_VALID;
}
