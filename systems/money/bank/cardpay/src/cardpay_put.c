#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/bank/cardpay/src/cardpay_glue.h"

static bool reject(ev_out *out, const bank_cardpay_sale *sale, uint8_t reason) {
    bank_cardpay_rejected rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.command = BANK_CARDPAY_COMMAND_PUT_TAKEN_UP_TO;
    if (sale != NULL) {
        memcpy(rejected.sale, sale->sale_id, BANK_ID_BYTES);
        rejected.night = sale->night;
        rejected.command = BANK_CARDPAY_COMMAND_PUT_SALE;
    }
    rejected.reason = reason;
    return cardpay_emit_rejected(out, &rejected);
}

static uint8_t sale_refusal(const money_bank_bank *bank, const bank_cardpay_sale *sale, const bank_cardpay_sale *kept) {
    uint8_t problem = cardpay_sale_problem(sale);
    if (problem != CARDPAY_NO_PROBLEM) return problem;
    if (kept == NULL && sale->night <= money_bank_frozen_up_to(bank)) return BANK_CARDPAY_REJECT_TOO_OLD;
    if (money_bank_night_needs_room(bank, sale->night)) return BANK_CARDPAY_REJECT_FULL;
    return CARDPAY_NO_PROBLEM;
}

void cardpay_on_put_sale(const ev_view *view, const ev_head *head, const bank_cardpay_sale *event, ev_out *out) {
    const money_bank_bank *bank = cardpay_read_bank(view);
    const bank_cardpay_sale *kept;
    uint8_t refusal;
    (void)head;
    if (bank == NULL) return;
    kept = money_bank_sale_of(bank, event->sale_id);
    refusal = sale_refusal(bank, event, kept);
    if (refusal != CARDPAY_NO_PROBLEM) {
        (void)reject(out, event, refusal);
        return;
    }
    if (kept != NULL && memcmp(kept, event, sizeof *event) == 0) return;
    (void)cardpay_emit_sale_set(out, event);
}

static bool mark_adds_nothing(int64_t stored, int64_t up_to_utc) {
    if (up_to_utc <= stored) return true;
    if (up_to_utc - CARDPAY_TAKEN_STEP_S >= stored) return false;
    return eutime_night(up_to_utc, MONEY_BANK_UTC_OFFSET_S) == eutime_night(stored, MONEY_BANK_UTC_OFFSET_S);
}

void cardpay_on_put_taken_up_to(const ev_view *view, const ev_head *head, const bank_cardpay_mark *event, ev_out *out) {
    const money_bank_bank *bank = cardpay_read_bank(view);
    (void)head;
    if (bank == NULL) return;
    if (!cardpay_mark_valid(event->up_to_utc)) {
        (void)reject(out, NULL, BANK_CARDPAY_REJECT_BAD_TIME);
        return;
    }
    if (mark_adds_nothing(money_bank_taken_up_to(bank), event->up_to_utc)) return;
    (void)cardpay_emit_taken_up_to(out, event);
}
