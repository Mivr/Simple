#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/sales/src/sales_night.h"

void sales_normalise(money_sales_receipt *receipt) {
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

static bool night_valid(const money_sales_receipt *receipt) {
    if (receipt->night < MONEY_NIGHT_MIN || receipt->night > MONEY_NIGHT_MAX || receipt->complete_utc < 0) return false;
    if (receipt->status != MONEY_RECEIPT_COMPLETE) return true;
    return receipt->complete_utc > 0 &&
           eutime_night(receipt->complete_utc, MONEY_SALES_SHARED_UTC_OFFSET_S) == receipt->night;
}

static bool amount_valid(int32_t cents) {
    return cents >= 0 && cents <= MONEY_RECEIPT_MAX_CENTS;
}

static bool amounts_valid(const money_sales_receipt *receipt) {
    int64_t payments = (int64_t)receipt->cash_cents + receipt->card_cents + receipt->other_cents;
    return amount_valid(receipt->cash_cents) && amount_valid(receipt->card_cents) && amount_valid(receipt->other_cents) &&
           amount_valid(receipt->tip_cents) && receipt->tip_cents <= payments;
}

uint8_t sales_receipt_problem(const money_sales_receipt *receipt) {
    if (!fields_valid(receipt)) return MONEY_SALES_REJECT_BAD_FIELD;
    if (!night_valid(receipt)) return SALES_REJECT_BAD_NIGHT;
    if (!amounts_valid(receipt)) return SALES_REJECT_BAD_AMOUNT;
    return SALES_VALID;
}

bool sales_mark_valid(int64_t up_to_utc) {
    int64_t last_end = eutime_night_start_utc(MONEY_NIGHT_MAX + 1, MONEY_SALES_SHARED_UTC_OFFSET_S);
    return up_to_utc > 0 && up_to_utc < last_end;
}

money_sales_shared_kept sales_kept_of(const money_sales_receipt *receipt) {
    money_sales_shared_kept kept;
    memset(&kept, 0, sizeof kept);
    kept.receipt = receipt->receipt;
    kept.night = receipt->night;
    kept.complete_utc = receipt->status == MONEY_RECEIPT_COMPLETE ? receipt->complete_utc : 0;
    kept.cash_cents = receipt->cash_cents;
    kept.card_cents = receipt->card_cents;
    kept.other_cents = receipt->other_cents;
    kept.tip_cents = receipt->tip_cents;
    kept.reg = receipt->reg;
    kept.status = receipt->status;
    kept.kind = receipt->kind;
    return kept;
}

bool sales_kept_matches(const money_sales_shared_kept *kept, const money_sales_receipt *receipt) {
    money_sales_shared_kept delivered = sales_kept_of(receipt);
    delivered.complete_utc = kept->complete_utc;
    return memcmp(kept, &delivered, sizeof delivered) == 0;
}

int64_t sales_total_in_range(int64_t cents) {
    if (cents < 0) return 0;
    return cents > MONEY_NIGHT_MAX_CENTS ? MONEY_NIGHT_MAX_CENTS : cents;
}
