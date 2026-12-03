#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/bank/cardpay/src/cardpay_glue.h"

static bool id_is_zero(const uint8_t sale_id[BANK_ID_BYTES]) {
    for (uint32_t position = 0; position < BANK_ID_BYTES; position++) {
        if (sale_id[position] != 0) return false;
    }
    return true;
}

bool cardpay_night_in_range(int32_t night) {
    return night >= BANK_DAY_MIN && night <= BANK_DAY_MAX;
}

static bool fields_valid(const bank_cardpay_sale *sale) {
    return !id_is_zero(sale->sale_id) && sale->status >= BANK_SALE_FINISHED && sale->status <= BANK_SALE_OTHER &&
           (sale->flags & ~BANK_SALE_FLAGS_ALL) == 0 && sale->reserved == 0;
}

static bool night_valid(const bank_cardpay_sale *sale) {
    return cardpay_night_in_range(sale->night) && sale->ins_utc > 0 &&
           eutime_night(sale->ins_utc, MONEY_BANK_UTC_OFFSET_S) == sale->night;
}

static int64_t magnitude(int32_t cents) {
    return cents < 0 ? -(int64_t)cents : (int64_t)cents;
}

static bool amounts_valid(const bank_cardpay_sale *sale) {
    int64_t amount = magnitude(sale->amount_cents);
    return amount <= BANK_SALE_MAX_CENTS && sale->tip_cents >= 0 && sale->tip_cents <= amount &&
           sale->commission_cents >= 0 && sale->commission_cents <= BANK_SALE_MAX_CENTS;
}

uint8_t cardpay_sale_problem(const bank_cardpay_sale *sale) {
    if (!fields_valid(sale)) return BANK_CARDPAY_REJECT_BAD_FIELD;
    if (!night_valid(sale)) return BANK_CARDPAY_REJECT_BAD_NIGHT;
    if (!amounts_valid(sale)) return BANK_CARDPAY_REJECT_BAD_AMOUNT;
    return CARDPAY_NO_PROBLEM;
}

bool cardpay_mark_valid(int64_t up_to_utc) {
    return up_to_utc > 0 && up_to_utc < eutime_night_start_utc(BANK_DAY_MAX + 1, MONEY_BANK_UTC_OFFSET_S);
}

int64_t cardpay_difference(int64_t left, int64_t right) {
    if (right < 0 && left > INT64_MAX + right) return INT64_MAX;
    if (right > 0 && left < INT64_MIN + right) return INT64_MIN;
    return left - right;
}
