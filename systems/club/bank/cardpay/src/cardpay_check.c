#include "lib/fmt/eutime/eutime.h"
#include "systems/club/bank/cardpay/src/cardpay_internal.h"

const ev_type_t *cardpay_row(uint16_t type_id) {
    size_t row;
    for (row = 0; row < cardpay_n_types; row++) {
        if (cardpay_types[row].id == type_id) return &cardpay_types[row];
    }
    return NULL;
}

bool cardpay_night_in_range(int32_t night) {
    return night >= CARDPAY_NIGHT_MIN && night <= CARDPAY_NIGHT_MAX;
}

bool cardpay_id_is_zero(const uint8_t sale_id[CLUB_ID_BYTES]) {
    size_t position;
    for (position = 0; position < CLUB_ID_BYTES; position++) {
        if (sale_id[position] != 0) return false;
    }
    return true;
}

static bool sale_fields_ok(const cardpay_sale_t *sale) {
    return !cardpay_id_is_zero(sale->sale_id) && sale->status >= CARDPAY_STATUS_FINISHED &&
           sale->status <= CARDPAY_STATUS_OTHER && (sale->flags & ~CARDPAY_FLAGS_KNOWN) == 0 && sale->reserved == 0;
}

static bool sale_night_ok(const cardpay_sale_t *sale) {
    return cardpay_night_in_range(sale->night) && sale->ins_utc > 0 &&
           eutime_night(sale->ins_utc, CLUB_UTC_OFFSET_S) == sale->night;
}

static int64_t magnitude(int32_t cents) {
    return cents < 0 ? -(int64_t)cents : (int64_t)cents;
}

static bool sale_amounts_ok(const cardpay_sale_t *sale) {
    int64_t amount = magnitude(sale->amount_cents);
    return amount <= CARDPAY_SALE_MAX_CENTS && sale->tip_cents >= 0 && sale->tip_cents <= amount &&
           sale->commission_cents >= 0 && sale->commission_cents <= CARDPAY_SALE_MAX_CENTS;
}

uint8_t cardpay_sale_problem(const cardpay_sale_t *sale) {
    if (!sale_fields_ok(sale)) return CARDPAY_REJECT_BAD_FIELD;
    if (!sale_night_ok(sale)) return CARDPAY_REJECT_BAD_NIGHT;
    if (!sale_amounts_ok(sale)) return CARDPAY_REJECT_BAD_AMOUNT;
    return CARDPAY_VALID;
}

uint8_t cardpay_mark_problem(const cardpay_taken_up_to_t *mark) {
    int64_t last_end = eutime_night_start_utc(CARDPAY_NIGHT_MAX + 1, CLUB_UTC_OFFSET_S);
    if (mark->up_to_utc <= 0 || mark->up_to_utc >= last_end) return CARDPAY_REJECT_BAD_TIME;
    return CARDPAY_VALID;
}
