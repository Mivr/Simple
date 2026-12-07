#ifndef SYSTEMS_MONEY_BANK_CARDPAY_CARDPAY_H
#define SYSTEMS_MONEY_BANK_CARDPAY_CARDPAY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"

enum {
    CARDPAY_NIGHT_SALES_MAX = 1024,
    CARDPAY_NIGHT_RECEIPTS_MAX = 1024,
    CARDPAY_TAKEN_STEP_S = 600,
    CARDPAY_MATCH_NEAR_S = 600,
    CARDPAY_MATCH_FAR_S = 3600,
    CARDPAY_GAP_MIN_CENTS = 100,
    CARDPAY_MATCH_BYTES = 20592
};

typedef struct cardpay_match {
    int32_t night;
    uint8_t viva_final;
    uint8_t fiscal_final;
    uint8_t viva_whole;
    uint8_t fiscal_whole;
    uint32_t viva_sales;
    uint32_t fiscal_receipts;
    uint32_t matched_near;
    uint32_t matched_far;
    uint32_t viva_left;
    uint32_t fiscal_left;
    uint32_t not_counted;
    uint8_t truncated;
    uint8_t reserved[3];
    int64_t viva_cents;
    int64_t viva_tip_cents;
    int64_t viva_other_cents;
    int64_t not_counted_cents;
    int64_t fiscal_card_cents;
    int64_t fiscal_tip_cents;
    int64_t difference_cents;
    int64_t viva_left_cents;
    int64_t fiscal_left_cents;
    uint16_t viva_pair[CARDPAY_NIGHT_SALES_MAX];
    uint16_t fiscal_pair[CARDPAY_NIGHT_RECEIPTS_MAX];
    const bank_cardpay_sale *viva[CARDPAY_NIGHT_SALES_MAX];
    const money_sales_shared_kept *fiscal[CARDPAY_NIGHT_RECEIPTS_MAX];
} cardpay_match;

_Static_assert(offsetof(cardpay_match, viva_sales) == 8, "cardpay_match has no implicit padding");
_Static_assert(offsetof(cardpay_match, truncated) == 36, "cardpay_match has no implicit padding");
_Static_assert(offsetof(cardpay_match, viva_cents) == 40, "cardpay_match has no implicit padding");
_Static_assert(offsetof(cardpay_match, viva_pair) == 112, "cardpay_match has no implicit padding");
_Static_assert(sizeof(cardpay_match) == CARDPAY_MATCH_BYTES, "a match is 20,592 bytes");
_Static_assert(CARDPAY_NIGHT_RECEIPTS_MAX <= UINT16_MAX, "a pair index fits 16 bits");

extern const ev_module cardpay_module;

bool cardpay_match_night(const money_bank_bank *bank, const money_sales_shared_sales *sales, int32_t night,
                         cardpay_match *match);
bool cardpay_gap(const money_bank_bank *bank, const money_sales_shared_sales *sales, int32_t night,
                 int64_t *gap_cents);

#endif
