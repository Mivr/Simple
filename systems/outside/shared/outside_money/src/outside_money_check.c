#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/shared/outside_money/src/outside_money_part.h"

enum { SALE_FLAGS_KNOWN = BANK_SALE_FLAGS_ALL };

static bool night_valid(int32_t night) {
    return night >= MONEY_NIGHT_MIN && night <= MONEY_NIGHT_MAX;
}

static int64_t end_of_last_night(void) {
    return eutime_night_start_utc(MONEY_NIGHT_MAX + 1, OUTSIDE_MONEY_UTC_OFFSET_S);
}

static bool receipt_fields_valid(const money_sales_receipt *receipt) {
    return receipt->receipt != 0 && receipt->reg >= MONEY_REG_DOOR && receipt->reg <= MONEY_REG_OTHER &&
           receipt->status >= MONEY_RECEIPT_OPEN && receipt->status <= MONEY_RECEIPT_VOID &&
           receipt->kind >= MONEY_RECEIPT_SALE && receipt->kind <= MONEY_RECEIPT_REFUND &&
           outside_money_all_zero(receipt->reserved, sizeof receipt->reserved);
}

static bool receipt_time_valid(const money_sales_receipt *receipt) {
    if (!night_valid(receipt->night) || receipt->complete_utc < 0) return false;
    if (receipt->status != MONEY_RECEIPT_COMPLETE) return true;
    if (receipt->complete_utc <= 0 || receipt->complete_utc >= end_of_last_night()) return false;
    return eutime_night(receipt->complete_utc, OUTSIDE_MONEY_UTC_OFFSET_S) == receipt->night;
}

static bool cents_valid(int32_t cents) {
    return cents >= 0 && cents <= MONEY_RECEIPT_MAX_CENTS;
}

static bool receipt_amounts_valid(const money_sales_receipt *receipt) {
    int64_t payments = (int64_t)receipt->cash_cents + receipt->card_cents + receipt->other_cents;
    return cents_valid(receipt->cash_cents) && cents_valid(receipt->card_cents) && cents_valid(receipt->other_cents) &&
           cents_valid(receipt->tip_cents) && receipt->tip_cents <= payments;
}

bool outside_money_receipt_valid(const money_sales_receipt *receipt) {
    return receipt_fields_valid(receipt) && receipt_time_valid(receipt) && receipt_amounts_valid(receipt);
}

static int64_t magnitude(int32_t cents) {
    return cents < 0 ? -(int64_t)cents : (int64_t)cents;
}

static bool sale_shape_valid(const bank_cardpay_sale *sale) {
    if (outside_money_all_zero(sale->sale_id, BANK_ID_BYTES) || sale->status < BANK_SALE_FINISHED) return false;
    return sale->status <= BANK_SALE_OTHER && (sale->flags & ~SALE_FLAGS_KNOWN) == 0 && sale->reserved == 0;
}

static bool sale_amounts_valid(const bank_cardpay_sale *sale) {
    int64_t amount = magnitude(sale->amount_cents);
    if (amount > BANK_SALE_MAX_CENTS || sale->tip_cents < 0 || sale->tip_cents > amount) return false;
    return sale->commission_cents >= 0 && sale->commission_cents <= BANK_SALE_MAX_CENTS;
}

bool outside_money_sale_valid(const bank_cardpay_sale *sale) {
    if (!sale_shape_valid(sale) || !night_valid(sale->night) || sale->ins_utc <= 0) return false;
    return eutime_night(sale->ins_utc, OUTSIDE_MONEY_UTC_OFFSET_S) == sale->night && sale_amounts_valid(sale);
}

bool outside_money_card_mark_valid(const bank_cardpay_mark *mark) {
    return mark->up_to_utc > 0 && mark->up_to_utc < end_of_last_night();
}

static bool balance_cents_valid(int64_t cents) {
    return cents >= -BANK_BALANCE_MAX_CENTS && cents <= BANK_BALANCE_MAX_CENTS;
}

bool outside_money_balance_valid(const bank_wallet_balance *balance) {
    if (balance->wallet == 0 || balance->currency == 0 || balance->currency > BANK_CURRENCY_MAX) return false;
    if (balance->primary > 1 || !outside_money_all_zero(balance->reserved, sizeof balance->reserved)) return false;
    if (!balance_cents_valid(balance->amount_cents) || !balance_cents_valid(balance->available_cents)) return false;
    return balance_cents_valid(balance->overdraft_cents) && balance->changed_utc > 0;
}

bool outside_money_txn_valid(const bank_wallet_txn *txn) {
    if (outside_money_all_zero(txn->txn_id, BANK_ID_BYTES) || txn->text_len > BANK_TXN_TEXT_MAX) return false;
    if (!outside_money_all_zero(txn->text + txn->text_len, (size_t)(BANK_TXN_TEXT_MAX - txn->text_len))) return false;
    if (!balance_cents_valid(txn->amount_cents) || !balance_cents_valid(txn->balance_after_cents)) return false;
    return txn->created_utc > 0;
}
