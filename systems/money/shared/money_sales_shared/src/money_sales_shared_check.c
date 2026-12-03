#include "lib/fmt/eutime/eutime.h"
#include "systems/money/shared/money_sales_shared/src/money_sales_shared_part.h"

void money_sales_shared_normalise(money_sales_receipt *receipt) {
    if (receipt->status != MONEY_RECEIPT_VOID) return;
    receipt->cash_cents = 0;
    receipt->card_cents = 0;
    receipt->other_cents = 0;
    receipt->tip_cents = 0;
}

static bool bytes_are_zero(const uint8_t *bytes, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

static bool fields_valid(const money_sales_receipt *receipt) {
    return receipt->receipt != 0 && receipt->reg >= MONEY_REG_DOOR && receipt->reg <= MONEY_REG_OTHER &&
           receipt->status >= MONEY_RECEIPT_OPEN && receipt->status <= MONEY_RECEIPT_VOID &&
           receipt->kind >= MONEY_RECEIPT_SALE && receipt->kind <= MONEY_RECEIPT_REFUND &&
           bytes_are_zero(receipt->reserved, sizeof receipt->reserved);
}

static bool completed_in_its_night(const money_sales_receipt *receipt) {
    int64_t end = eutime_night_start_utc(MONEY_NIGHT_MAX + 1, MONEY_SALES_SHARED_UTC_OFFSET_S);
    if (receipt->complete_utc <= 0 || receipt->complete_utc >= end) return false;
    return eutime_night(receipt->complete_utc, MONEY_SALES_SHARED_UTC_OFFSET_S) == receipt->night;
}

static bool time_valid(const money_sales_receipt *receipt) {
    if (!money_sales_shared_night_valid(receipt->night) || receipt->complete_utc < 0) return false;
    if (receipt->status != MONEY_RECEIPT_COMPLETE) return true;
    return completed_in_its_night(receipt);
}

static bool amount_valid(int32_t cents) {
    return cents >= 0 && cents <= MONEY_RECEIPT_MAX_CENTS;
}

static bool amounts_valid(const money_sales_receipt *receipt) {
    int64_t payments = (int64_t)receipt->cash_cents + receipt->card_cents + receipt->other_cents;
    return amount_valid(receipt->cash_cents) && amount_valid(receipt->card_cents) && amount_valid(receipt->other_cents) &&
           amount_valid(receipt->tip_cents) && receipt->tip_cents <= payments;
}

bool money_sales_shared_receipt_valid(const money_sales_receipt *receipt) {
    return fields_valid(receipt) && time_valid(receipt) && amounts_valid(receipt);
}

static bool night_amount_valid(int64_t cents) {
    return cents >= 0 && cents <= MONEY_NIGHT_MAX_CENTS;
}

bool money_sales_shared_totals_valid(const money_sales_night_totals *totals) {
    return totals->reserved == 0 && money_sales_shared_night_valid(totals->night) &&
           night_amount_valid(totals->bar_cents) && night_amount_valid(totals->door_cents);
}
