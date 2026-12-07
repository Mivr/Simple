#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/bank/cardpay/tests/cardpay_model.h"

enum { OFFSET_S = 7200, OLD_NIGHTS = 2048, OLD_KEPT = 8192, KNOWN_FLAGS = 3, LIMIT_CENTS = 10000000 };

static bool same_id(const uint8_t *left, const uint8_t *right) {
    uint64_t left_half[2];
    uint64_t right_half[2];
    memcpy(left_half, left, sizeof left_half);
    memcpy(right_half, right, sizeof right_half);
    return ((left_half[0] ^ right_half[0]) | (left_half[1] ^ right_half[1])) == 0;
}

static bool zero_id(const uint8_t *sale_id) {
    static const uint8_t zero[BANK_ID_BYTES];
    return same_id(sale_id, zero);
}

static const bank_cardpay_sale *kept_sale(const money_bank_bank *bank, const uint8_t *sale_id) {
    if (zero_id(sale_id)) return NULL;
    for (uint32_t slot = 0; slot < OLD_KEPT; slot++) {
        if (same_id(bank->kept[slot].sale_id, sale_id)) return &bank->kept[slot];
    }
    return NULL;
}

static bool night_needs_room(const money_bank_bank *bank, int32_t night) {
    uint32_t used = bank->n_nights > OLD_NIGHTS ? OLD_NIGHTS : bank->n_nights;
    for (uint32_t index = 0; index < used; index++) {
        if (bank->night[index].night == night) return false;
    }
    return used == OLD_NIGHTS;
}

static bool bad_field(const bank_cardpay_sale *sale) {
    if (zero_id(sale->sale_id) || sale->reserved != 0) return true;
    if (sale->status < 1 || sale->status > 7) return true;
    return (sale->flags | KNOWN_FLAGS) != KNOWN_FLAGS;
}

static bool bad_night(const bank_cardpay_sale *sale) {
    if (sale->night < BANK_DAY_MIN || sale->night > BANK_DAY_MAX) return true;
    if (sale->ins_utc < 1) return true;
    return eutime_night(sale->ins_utc, OFFSET_S) != sale->night;
}

static bool bad_amount(const bank_cardpay_sale *sale) {
    int64_t amount = sale->amount_cents;
    if (amount < 0) amount = -amount;
    if (amount > LIMIT_CENTS || sale->commission_cents < 0 || sale->commission_cents > LIMIT_CENTS) return true;
    return sale->tip_cents < 0 || sale->tip_cents > amount;
}

static uint8_t sale_reason(const money_bank_bank *bank, const bank_cardpay_sale *sale, const bank_cardpay_sale *kept) {
    if (bad_field(sale)) return BANK_CARDPAY_REJECT_BAD_FIELD;
    if (bad_night(sale)) return BANK_CARDPAY_REJECT_BAD_NIGHT;
    if (bad_amount(sale)) return BANK_CARDPAY_REJECT_BAD_AMOUNT;
    if (kept == NULL && sale->night <= bank->frozen_up_to_night) return BANK_CARDPAY_REJECT_TOO_OLD;
    if (night_needs_room(bank, sale->night)) return BANK_CARDPAY_REJECT_FULL;
    return 0;
}

static void answer(model_result *result, uint16_t kind, const void *bytes, uint32_t length) {
    result->count = 1;
    result->kind = kind;
    result->length = length;
    memcpy(result->bytes, bytes, length);
}

static void refuse(model_result *result, const bank_cardpay_sale *sale, uint8_t reason) {
    bank_cardpay_rejected rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.command = sale == NULL ? 2 : 1;
    rejected.reason = reason;
    if (sale != NULL) {
        memcpy(rejected.sale, sale->sale_id, BANK_ID_BYTES);
        rejected.night = sale->night;
    }
    answer(result, BANK_CARDPAY_REJECTED, &rejected, sizeof rejected);
}

static void decide_sale(const money_bank_bank *bank, const bank_cardpay_sale *sale, model_result *result) {
    const bank_cardpay_sale *kept = kept_sale(bank, sale->sale_id);
    uint8_t reason = sale_reason(bank, sale, kept);
    if (reason != 0) {
        refuse(result, sale, reason);
        return;
    }
    if (kept != NULL && memcmp(kept, sale, sizeof *sale) == 0) return;
    answer(result, BANK_CARDPAY_SALE_SET, sale, sizeof *sale);
}

static void decide_mark(const money_bank_bank *bank, const bank_cardpay_mark *mark, model_result *result) {
    int64_t limit = eutime_night_start_utc(BANK_DAY_MAX + 1, OFFSET_S);
    int64_t stored = bank->taken_up_to_utc;
    int64_t wanted = mark->up_to_utc;
    if (wanted <= 0 || wanted >= limit) {
        refuse(result, NULL, BANK_CARDPAY_REJECT_BAD_TIME);
        return;
    }
    if (wanted <= stored) return;
    if ((uint64_t)wanted - (uint64_t)stored < CARDPAY_TAKEN_STEP_S &&
        eutime_night(wanted, OFFSET_S) == eutime_night(stored, OFFSET_S)) {
        return;
    }
    answer(result, BANK_CARDPAY_TAKEN_UP_TO, mark, sizeof *mark);
}

void cardpay_model_decide(const money_bank_bank *bank, const fuzz_record *input, model_result *result) {
    bank_cardpay_sale sale;
    bank_cardpay_mark mark;
    memset(result, 0, sizeof *result);
    if (input->kind == BANK_CARDPAY_PUT_SALE) {
        memcpy(&sale, input->bytes, sizeof sale);
        decide_sale(bank, &sale, result);
        return;
    }
    memcpy(&mark, input->bytes, sizeof mark);
    decide_mark(bank, &mark, result);
}

int64_t model_minus(int64_t left, int64_t right) {
    if ((left < 0) == (right < 0)) return left - right;
    if (left >= 0) return left > INT64_MAX + right ? INT64_MAX : left - right;
    return left < INT64_MIN + right ? INT64_MIN : left - right;
}
