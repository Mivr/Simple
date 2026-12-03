#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/argcode/argcode.h"
#include "systems/money/shared/money_bank/src/money_bank_part.h"

bool money_bank_bytes_zero(const void *bytes, size_t count) {
    const uint8_t *byte = bytes;
    for (size_t position = 0; position < count; position++) {
        if (byte[position] != 0) return false;
    }
    return true;
}

bool money_bank_id_is_zero(const uint8_t sale_id[BANK_ID_BYTES]) {
    return money_bank_bytes_zero(sale_id, BANK_ID_BYTES);
}

bool money_bank_night_in_range(int32_t night) {
    return night >= MONEY_BANK_NIGHT_MIN && night <= MONEY_BANK_NIGHT_MAX;
}

static bool sale_fields_valid(const bank_cardpay_sale *sale) {
    return !money_bank_id_is_zero(sale->sale_id) && sale->status >= BANK_SALE_FINISHED &&
           sale->status <= BANK_SALE_OTHER && (sale->flags & ~MONEY_BANK_FLAGS_KNOWN) == 0 && sale->reserved == 0;
}

static bool sale_night_valid(const bank_cardpay_sale *sale) {
    return money_bank_night_in_range(sale->night) && sale->ins_utc > 0 &&
           eutime_night(sale->ins_utc, MONEY_BANK_UTC_OFFSET_S) == sale->night;
}

static int64_t magnitude(int32_t cents) {
    return cents < 0 ? -(int64_t)cents : (int64_t)cents;
}

static bool sale_amounts_valid(const bank_cardpay_sale *sale) {
    int64_t amount = magnitude(sale->amount_cents);
    return amount <= MONEY_BANK_SALE_MAX_CENTS && sale->tip_cents >= 0 && sale->tip_cents <= amount &&
           sale->commission_cents >= 0 && sale->commission_cents <= MONEY_BANK_SALE_MAX_CENTS;
}

bool money_bank_sale_valid(const bank_cardpay_sale *sale) {
    return sale_fields_valid(sale) && sale_night_valid(sale) && sale_amounts_valid(sale);
}

bool money_bank_mark_valid(const bank_cardpay_mark *mark) {
    int64_t last_end = eutime_night_start_utc(MONEY_BANK_NIGHT_MAX + 1, MONEY_BANK_UTC_OFFSET_S);
    return mark->up_to_utc > 0 && mark->up_to_utc < last_end;
}

static bool added_numbers_valid(const bank_payreq_added *event) {
    return event->request >= 1 && event->request <= MONEY_BANK_REQUESTS_CAP && event->requested_by != 0 &&
           event->amount_cents >= 1 && event->amount_cents <= MONEY_BANK_REQUEST_MAX_CENTS &&
           event->due_day >= MONEY_BANK_NIGHT_MIN && event->due_day <= MONEY_BANK_NIGHT_MAX;
}

static bool added_iban_valid(const bank_payreq_added *event) {
    core_str_t iban = {event->iban, event->iban_len};
    if (event->iban_len < BANK_IBAN_MIN || event->iban_len > BANK_IBAN_MAX) return false;
    if (!money_bank_bytes_zero(event->iban + event->iban_len, (size_t)(BANK_IBAN_MAX - event->iban_len))) return false;
    return argcode_iban_valid(iban);
}

static bool added_reason_valid(const bank_payreq_added *event, size_t tail_bytes) {
    if (event->reason_len > MONEY_BANK_REASON_MAX || tail_bytes != event->reason_len) return false;
    if (event->text_missing > 1) return false;
    return (event->reason_len == 0) == (event->text_missing == 1);
}

bool money_bank_added_valid(const bank_payreq_added *event, size_t tail_bytes) {
    return added_numbers_valid(event) && added_iban_valid(event) && added_reason_valid(event, tail_bytes) &&
           money_bank_bytes_zero(event->reserved, sizeof event->reserved);
}

bool money_bank_payment_valid(const bank_payreq_payment_marked *event) {
    bool without_txn = money_bank_id_is_zero(event->txn);
    if (event->marked_by == 0 || !money_bank_bytes_zero(event->reserved, sizeof event->reserved)) return false;
    if (event->paid_by == BANK_PAID_BY_PERSON) return without_txn;
    return event->paid_by == BANK_PAID_BY_WALLET && !without_txn;
}
