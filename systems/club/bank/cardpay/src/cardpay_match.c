#include <string.h>

#include "systems/club/bank/cardpay/src/cardpay_internal.h"

enum { NO_RECEIPT = CARDPAY_NIGHT_RECEIPTS_MAX };

static void set_flags(const cardpay_slice_t *cardpay, const sales_slice_t *sales, cardpay_match_t *out) {
    out->viva_final = cardpay_night_final(cardpay, out->night) ? 1u : 0u;
    out->fiscal_final = sales_night_final(sales, out->night) ? 1u : 0u;
    out->viva_whole = out->night > cardpay_frozen_up_to(cardpay) ? 1u : 0u;
    out->fiscal_whole = out->night > sales_frozen_up_to(sales) ? 1u : 0u;
}

static void set_totals(const cardpay_slice_t *cardpay, const sales_slice_t *sales, cardpay_match_t *out) {
    const cardpay_night_t *viva = cardpay_night(cardpay, out->night);
    const sales_night_t *fiscal = sales_night(sales, out->night);
    if (viva != NULL) {
        out->viva_cents = viva->amount_cents;
        out->viva_tip_cents = viva->tip_cents;
        out->viva_other_cents = viva->other_cents;
        out->not_counted = viva->not_counted;
        out->not_counted_cents = viva->not_counted_cents;
    }
    if (fiscal != NULL) {
        out->fiscal_card_cents = fiscal->card_cents;
        out->fiscal_tip_cents = fiscal->tip_cents;
    }
    out->difference_cents = out->viva_cents - out->fiscal_card_cents;
}

static void list_viva(const cardpay_slice_t *cardpay, cardpay_match_t *out) {
    size_t found;
    size_t listed =
        cardpay_collect(cardpay, out->night, CARDPAY_LIST_COUNTED_TILL, out->viva, CARDPAY_NIGHT_SALES_MAX, &found);
    out->viva_sales = (uint32_t)listed;
    if (found > listed) out->truncated = 1;
}

static bool pairs_by_card(const sales_kept_t *receipt) {
    return receipt->kind == SALES_KIND_SALE && receipt->card_cents > 0;
}

static void list_fiscal(const sales_slice_t *sales, cardpay_match_t *out) {
    const sales_night_t *record = sales_night(sales, out->night);
    size_t listed, kept = 0, position;
    if (record == NULL) return;
    listed = sales_night_receipts(sales, out->night, out->fiscal, CARDPAY_NIGHT_RECEIPTS_MAX);
    for (position = 0; position < listed; position++) {
        if (pairs_by_card(out->fiscal[position])) out->fiscal[kept++] = out->fiscal[position];
    }
    for (position = kept; position < listed; position++) out->fiscal[position] = NULL;
    out->fiscal_receipts = (uint32_t)kept;
    if ((uint64_t)record->receipts + record->refunds > listed) out->truncated = 1;
}

static int64_t distance_s(const sales_kept_t *receipt, const cardpay_sale_t *sale) {
    int64_t apart = receipt->complete_utc - sale->ins_utc;
    return apart < 0 ? -apart : apart;
}

static size_t nearest_receipt(const cardpay_match_t *out, const cardpay_sale_t *sale, int64_t window_s) {
    size_t best = NO_RECEIPT, position;
    int64_t best_distance = 0;
    for (position = 0; position < out->fiscal_receipts; position++) {
        int64_t distance;
        if (out->fiscal_pair[position] != 0 || out->fiscal[position]->card_cents != sale->amount_cents) continue;
        distance = distance_s(out->fiscal[position], sale);
        if (distance > window_s) continue;
        if (best == NO_RECEIPT || distance < best_distance) {
            best = position;
            best_distance = distance;
        }
    }
    return best;
}

static uint32_t pair_round(cardpay_match_t *out, int64_t window_s) {
    uint32_t paired = 0, sale_at;
    for (sale_at = 0; sale_at < out->viva_sales; sale_at++) {
        size_t receipt_at;
        if (out->viva_pair[sale_at] != 0) continue;
        receipt_at = nearest_receipt(out, out->viva[sale_at], window_s);
        if (receipt_at == NO_RECEIPT) continue;
        out->viva_pair[sale_at] = (uint16_t)(receipt_at + 1u);
        out->fiscal_pair[receipt_at] = (uint16_t)(sale_at + 1u);
        paired++;
    }
    return paired;
}

static void count_left(cardpay_match_t *out) {
    uint32_t position;
    for (position = 0; position < out->viva_sales; position++) {
        if (out->viva_pair[position] != 0) continue;
        out->viva_left++;
        out->viva_left_cents += out->viva[position]->amount_cents;
    }
    for (position = 0; position < out->fiscal_receipts; position++) {
        if (out->fiscal_pair[position] != 0) continue;
        out->fiscal_left++;
        out->fiscal_left_cents += out->fiscal[position]->card_cents;
    }
}

static void pair_whole_night(const cardpay_slice_t *cardpay, const sales_slice_t *sales, cardpay_match_t *out) {
    list_viva(cardpay, out);
    list_fiscal(sales, out);
    out->matched_near = pair_round(out, CARDPAY_MATCH_NEAR_S);
    out->matched_far = pair_round(out, CARDPAY_MATCH_FAR_S);
    count_left(out);
}

bool cardpay_match_night(const cardpay_slice_t *cardpay, const sales_slice_t *sales, int32_t night,
                         cardpay_match_t *out) {
    if (out == NULL) return false;
    memset(out, 0, sizeof *out);
    if (cardpay == NULL || !cardpay_night_in_range(night)) return false;
    out->night = night;
    set_flags(cardpay, sales, out);
    set_totals(cardpay, sales, out);
    if (out->viva_whole != 0 && out->fiscal_whole != 0) pair_whole_night(cardpay, sales, out);
    return true;
}

bool cardpay_gap(const cardpay_slice_t *cardpay, const sales_slice_t *sales, int32_t night, int64_t *gap_cents) {
    const cardpay_night_t *viva;
    const sales_night_t *fiscal;
    if (gap_cents != NULL) *gap_cents = 0;
    if (cardpay == NULL || sales == NULL || gap_cents == NULL) return false;
    if (!cardpay_night_final(cardpay, night) || !sales_night_final(sales, night)) return false;
    viva = cardpay_night(cardpay, night);
    fiscal = sales_night(sales, night);
    if (viva == NULL && fiscal == NULL) return false;
    *gap_cents = (viva != NULL ? viva->amount_cents : 0) - (fiscal != NULL ? fiscal->card_cents : 0);
    return *gap_cents > CARDPAY_GAP_MIN_CENTS;
}
