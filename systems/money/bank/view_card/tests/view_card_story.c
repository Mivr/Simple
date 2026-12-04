#include <string.h>

#include "systems/money/bank/view_card/tests/view_card_bench.h"

static bool odd_sunday(void) {
    bank_cardpay_sale tipped = card_sale_of(31, card_local("2026-11-29", 21, 0), 2200);
    bank_cardpay_sale other = card_sale_of(32, card_local("2026-11-29", 21, 5), 900);
    bank_cardpay_sale refunded = card_sale_of(33, card_local("2026-11-29", 21, 10), 500);
    tipped.tip_cents = 200;
    other.flags = 0;
    refunded.status = BANK_SALE_REFUNDED;
    return card_put_sale(&tipped) && card_put_sale(&other) && card_put_sale(&refunded) &&
           card_receipt(40, card_local("2026-11-29", 22, 0), 700, 0);
}

static bool week_first_half(void) {
    if (!card_sale(1, card_local("2026-11-25", 23, 0), 800)) return false;
    if (!card_receipt(1, card_local("2026-11-25", 23, 1), 800, 0)) return false;
    if (!card_sale(2, card_local("2026-11-26", 23, 0), 1000)) return false;
    return card_receipt(2, card_local("2026-11-26", 23, 2), 1200, 0);
}

bool card_story_week(void) {
    if (!card_open() || !week_first_half()) return false;
    if (!card_sale(3, card_local("2026-11-28", 23, 0), 3000) || !card_sale(4, card_local("2026-11-29", 1, 0), 2000)) {
        return false;
    }
    if (!card_receipt(3, card_local("2026-11-28", 23, 1), 4500, 500)) return false;
    if (!card_viva_up_to(card_local("2026-11-29", 18, 0)) || !card_receipts_up_to(card_local("2026-11-29", 18, 0))) {
        return false;
    }
    return odd_sunday();
}

bool card_story_list(void) {
    if (!card_open() || !week_first_half()) return false;
    if (!card_sale(3, card_local("2026-11-28", 23, 0), 3000) || !card_sale(4, card_local("2026-11-29", 1, 0), 2000)) {
        return false;
    }
    if (!card_receipt(3, card_local("2026-11-28", 23, 1), 4500, 500)) return false;
    if (!card_viva_up_to(card_local("2026-11-29", 18, 0)) || !card_receipts_up_to(card_local("2026-11-29", 18, 0))) {
        return false;
    }
    return card_receipt(40, card_local("2026-11-29", 22, 0), 700, 0);
}

static bool two_balances(void) {
    bank_wallet_balance balance;
    memset(&balance, 0, sizeof balance);
    balance.wallet = 100000000001u;
    balance.amount_cents = -1250;
    balance.available_cents = 48750;
    balance.overdraft_cents = 50000;
    balance.changed_utc = card_local("2026-11-30", 14, 5);
    balance.currency = VIEW_CARD_CURRENCY_EUR;
    return card_put_balance(&balance);
}

bool card_story_wallet(void) {
    if (!card_open() || !two_balances()) return false;
    if (!card_payee(card_ice_id, card_ice_iban, "Ice supplier", "Example Ice Ltd")) return false;
    if (!card_payee(card_sound_id, card_sound_iban, "Sound rental", "Example Audio Ltd")) return false;
    if (!card_payee_flagged(card_sound_id, card_sound_iban, BANK_BENEFICIARY_ARCHIVED)) return false;
    if (!card_payee(card_stools_id, card_other_iban, "Bar stools", "Example Seating Ltd")) return false;
    return card_payee_flagged(card_stools_id, card_other_iban, BANK_BENEFICIARY_GONE);
}
