#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/bank/cardpay/src/cardpay_glue.h"

static void set_flags(const money_bank_bank *bank, const money_sales_shared_sales *sales, cardpay_match *match) {
    match->viva_final = money_bank_night_final(bank, match->night) ? 1u : 0u;
    match->fiscal_final = money_sales_shared_night_final(sales, match->night) ? 1u : 0u;
    match->viva_whole = match->night > money_bank_frozen_up_to(bank) ? 1u : 0u;
    match->fiscal_whole = match->night > money_sales_shared_frozen_up_to(sales) ? 1u : 0u;
}

static void set_viva_totals(const money_bank_night *viva, cardpay_match *match) {
    if (viva == NULL) return;
    match->viva_cents = viva->amount_cents;
    match->viva_tip_cents = viva->tip_cents;
    match->viva_other_cents = viva->other_cents;
    match->not_counted = viva->not_counted;
    match->not_counted_cents = viva->not_counted_cents;
}

static void set_totals(const money_bank_bank *bank, const money_sales_shared_sales *sales, cardpay_match *match) {
    const money_sales_shared_night *fiscal = money_sales_shared_night_of(sales, match->night);
    set_viva_totals(money_bank_night_of(bank, match->night), match);
    if (fiscal != NULL) {
        match->fiscal_card_cents = fiscal->card_cents;
        match->fiscal_tip_cents = fiscal->tip_cents;
    }
    match->difference_cents = cardpay_difference(match->viva_cents, match->fiscal_card_cents);
}

bool cardpay_match_night(const money_bank_bank *bank, const money_sales_shared_sales *sales, int32_t night,
                         cardpay_match *match) {
    if (match == NULL) return false;
    memset(match, 0, sizeof *match);
    if (bank == NULL || !cardpay_night_in_range(night)) return false;
    match->night = night;
    set_flags(bank, sales, match);
    set_totals(bank, sales, match);
    if (match->viva_whole != 0 && match->fiscal_whole != 0) cardpay_pair_whole_night(bank, sales, match);
    return true;
}

static int64_t gap_of(const money_bank_bank *bank, const money_sales_shared_sales *sales, int32_t night,
                      bool *held) {
    const money_bank_night *viva = money_bank_night_of(bank, night);
    const money_sales_shared_night *fiscal = money_sales_shared_night_of(sales, night);
    int64_t viva_cents = viva != NULL ? viva->amount_cents : 0;
    int64_t fiscal_cents = fiscal != NULL ? fiscal->card_cents : 0;
    *held = viva != NULL || fiscal != NULL;
    return cardpay_difference(viva_cents, fiscal_cents);
}

bool cardpay_gap(const money_bank_bank *bank, const money_sales_shared_sales *sales, int32_t night,
                 int64_t *gap_cents) {
    bool held = false;
    int64_t gap;
    if (gap_cents != NULL) *gap_cents = 0;
    if (bank == NULL || sales == NULL || gap_cents == NULL) return false;
    if (!money_bank_night_final(bank, night) || !money_sales_shared_night_final(sales, night)) return false;
    gap = gap_of(bank, sales, night, &held);
    if (!held) return false;
    *gap_cents = gap;
    return gap > CARDPAY_GAP_MIN_CENTS;
}
