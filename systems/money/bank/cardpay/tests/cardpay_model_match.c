#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/bank/cardpay/tests/cardpay_model.h"

enum { OFFSET_S = 7200, OLD_NIGHTS = 2048, OLD_SALES_NIGHTS = 1024, OLD_KEPT = 8192, OLD_RECEIPTS = 4096 };

static const money_bank_night *viva_night(const model_night *night) {
    uint32_t used = night->bank->n_nights > OLD_NIGHTS ? OLD_NIGHTS : night->bank->n_nights;
    for (uint32_t index = 0; index < used; index++) {
        if (night->bank->night[index].night == night->night) return &night->bank->night[index];
    }
    return NULL;
}

static const money_sales_shared_night *fiscal_night(const model_night *night) {
    uint32_t used;
    if (night->sales == NULL) return NULL;
    used = night->sales->n_nights > OLD_SALES_NIGHTS ? OLD_SALES_NIGHTS : night->sales->n_nights;
    for (uint32_t index = 0; index < used; index++) {
        if (night->sales->nights[index].night == night->night) return &night->sales->nights[index];
    }
    return NULL;
}

static bool viva_final(const model_night *night) {
    return night->bank->taken_up_to_utc >= eutime_night_start_utc(night->night + 1, OFFSET_S);
}

static bool fiscal_final(const model_night *night) {
    const money_sales_shared_night *record = fiscal_night(night);
    if (night->sales == NULL) return false;
    if (record != NULL && record->source == MONEY_SOURCE_TOTALS) return true;
    return night->sales->taken_up_to_utc >= eutime_night_start_utc(night->night + 1, OFFSET_S);
}

static bool flags_agree(const model_night *night, const cardpay_match *match) {
    int32_t fiscal_frozen = night->sales == NULL ? 0 : night->sales->frozen_up_to_night;
    if (match->night != night->night || match->viva_final != (viva_final(night) ? 1 : 0)) return false;
    if (match->fiscal_final != (fiscal_final(night) ? 1 : 0)) return false;
    if (match->viva_whole != (night->night > night->bank->frozen_up_to_night ? 1 : 0)) return false;
    return match->fiscal_whole == (night->night > fiscal_frozen ? 1 : 0);
}

static bool totals_agree(const model_night *night, const cardpay_match *match) {
    const money_bank_night *viva = viva_night(night);
    const money_sales_shared_night *fiscal = fiscal_night(night);
    money_bank_night none = {0};
    money_sales_shared_night nothing;
    memset(&nothing, 0, sizeof nothing);
    if (viva == NULL) viva = &none;
    if (fiscal == NULL) fiscal = &nothing;
    if (match->viva_cents != viva->amount_cents || match->viva_tip_cents != viva->tip_cents) return false;
    if (match->viva_other_cents != viva->other_cents || match->not_counted != viva->not_counted) return false;
    if (match->not_counted_cents != viva->not_counted_cents) return false;
    if (match->fiscal_card_cents != fiscal->card_cents || match->fiscal_tip_cents != fiscal->tip_cents) return false;
    return match->difference_cents == model_minus(viva->amount_cents, fiscal->card_cents);
}

static bool till_sale_of(const bank_cardpay_sale *sale, int32_t night) {
    uint64_t halves[2];
    memcpy(halves, sale->sale_id, sizeof halves);
    if ((halves[0] == 0 && halves[1] == 0) || sale->night != night) return false;
    return sale->status == BANK_SALE_FINISHED && sale->type == 5 && (sale->flags & BANK_SALE_TILL) != 0;
}

static uint32_t till_sales(const model_night *night) {
    uint32_t count = 0;
    for (uint32_t slot = 0; slot < OLD_KEPT; slot++) count += till_sale_of(&night->bank->kept[slot], night->night);
    return count;
}

static uint32_t complete_receipts(const model_night *night, uint32_t *by_card) {
    uint32_t count = 0;
    *by_card = 0;
    for (uint32_t slot = 0; slot < OLD_RECEIPTS; slot++) {
        const money_sales_shared_kept *kept = &night->sales->kept[slot];
        if (kept->receipt == 0 || kept->night != night->night || kept->status != MONEY_RECEIPT_COMPLETE) continue;
        count++;
        *by_card += kept->kind == MONEY_RECEIPT_SALE && kept->card_cents > 0;
    }
    return count;
}

static bool in_order(const bank_cardpay_sale *before, const bank_cardpay_sale *sale) {
    if (before->ins_utc != sale->ins_utc) return before->ins_utc < sale->ins_utc;
    return memcmp(before->sale_id, sale->sale_id, BANK_ID_BYTES) < 0;
}

static bool viva_list_agrees(const model_night *night, const cardpay_match *match, uint32_t count) {
    uint32_t listed = count > CARDPAY_NIGHT_SALES_MAX ? CARDPAY_NIGHT_SALES_MAX : count;
    if (match->viva_sales != listed) return false;
    for (uint32_t index = 0; index < listed; index++) {
        const bank_cardpay_sale *sale = match->viva[index];
        if (sale == NULL || !till_sale_of(sale, night->night)) return false;
        if (index > 0 && !in_order(match->viva[index - 1u], sale)) return false;
    }
    return true;
}

static bool receipts_pair_by_card(const model_night *night, const cardpay_match *match) {
    for (uint32_t index = 0; index < match->fiscal_receipts; index++) {
        const money_sales_shared_kept *kept = match->fiscal[index];
        if (kept == NULL || kept->kind != MONEY_RECEIPT_SALE || kept->card_cents <= 0) return false;
        if (kept->night != night->night || kept->status != MONEY_RECEIPT_COMPLETE) return false;
    }
    return true;
}

static bool fiscal_list_agrees(const model_night *night, const cardpay_match *match, bool *cut) {
    const money_sales_shared_night *record = fiscal_night(night);
    uint32_t by_card = 0;
    uint32_t complete;
    uint32_t listed;
    *cut = false;
    if (record == NULL) return match->fiscal_receipts == 0;
    complete = complete_receipts(night, &by_card);
    listed = complete > CARDPAY_NIGHT_RECEIPTS_MAX ? CARDPAY_NIGHT_RECEIPTS_MAX : complete;
    *cut = (uint64_t)record->receipts + record->refunds > listed;
    if (complete <= CARDPAY_NIGHT_RECEIPTS_MAX && match->fiscal_receipts != by_card) return false;
    return receipts_pair_by_card(night, match);
}

static uint64_t apart(int64_t left, int64_t right) {
    if (left >= right) return (uint64_t)left - (uint64_t)right;
    return (uint64_t)right - (uint64_t)left;
}

static bool may_pair(const cardpay_match *match, uint32_t sale_at, uint32_t receipt_at) {
    const bank_cardpay_sale *sale = match->viva[sale_at];
    const money_sales_shared_kept *receipt = match->fiscal[receipt_at];
    return receipt->card_cents == sale->amount_cents &&
           apart(receipt->complete_utc, sale->ins_utc) <= CARDPAY_MATCH_FAR_S;
}

static bool pair_agrees(const cardpay_match *match, uint32_t sale_at, uint32_t *near, uint32_t *far) {
    uint32_t receipt_at = (uint32_t)match->viva_pair[sale_at] - 1u;
    if (receipt_at >= match->fiscal_receipts || match->fiscal_pair[receipt_at] != sale_at + 1u) return false;
    if (!may_pair(match, sale_at, receipt_at)) return false;
    if (apart(match->fiscal[receipt_at]->complete_utc, match->viva[sale_at]->ins_utc) <= CARDPAY_MATCH_NEAR_S) {
        (*near)++;
    } else {
        (*far)++;
    }
    return true;
}

static bool nothing_left_could_pair(const cardpay_match *match, uint32_t sale_at) {
    for (uint32_t receipt_at = 0; receipt_at < match->fiscal_receipts; receipt_at++) {
        if (match->fiscal_pair[receipt_at] == 0 && may_pair(match, sale_at, receipt_at)) return false;
    }
    return true;
}

static bool viva_pairs_agree(const cardpay_match *match) {
    uint32_t near = 0;
    uint32_t far = 0;
    uint32_t left = 0;
    int64_t left_cents = 0;
    for (uint32_t sale_at = 0; sale_at < match->viva_sales; sale_at++) {
        if (match->viva_pair[sale_at] != 0) {
            if (!pair_agrees(match, sale_at, &near, &far)) return false;
            continue;
        }
        if (!nothing_left_could_pair(match, sale_at)) return false;
        left++;
        left_cents += match->viva[sale_at]->amount_cents;
    }
    if (near != match->matched_near || far != match->matched_far) return false;
    return left == match->viva_left && left_cents == match->viva_left_cents;
}

static bool fiscal_pairs_agree(const cardpay_match *match) {
    uint32_t paired = 0;
    uint32_t left = 0;
    int64_t left_cents = 0;
    for (uint32_t receipt_at = 0; receipt_at < match->fiscal_receipts; receipt_at++) {
        if (match->fiscal_pair[receipt_at] != 0) {
            paired++;
            continue;
        }
        left++;
        left_cents += match->fiscal[receipt_at]->card_cents;
    }
    if (paired != match->matched_near + match->matched_far) return false;
    return left == match->fiscal_left && left_cents == match->fiscal_left_cents;
}

typedef struct model_pairs {
    uint16_t viva[CARDPAY_NIGHT_SALES_MAX];
    uint16_t fiscal[CARDPAY_NIGHT_RECEIPTS_MAX];
} model_pairs;

static model_pairs chosen;

static uint32_t closest(const cardpay_match *match, uint32_t sale_at, uint64_t window_s) {
    uint32_t best = UINT32_MAX;
    uint64_t best_apart = UINT64_MAX;
    for (uint32_t receipt_at = 0; receipt_at < match->fiscal_receipts; receipt_at++) {
        uint64_t distance = apart(match->fiscal[receipt_at]->complete_utc, match->viva[sale_at]->ins_utc);
        if (chosen.fiscal[receipt_at] != 0 || match->fiscal[receipt_at]->card_cents != match->viva[sale_at]->amount_cents) {
            continue;
        }
        if (distance > window_s || distance >= best_apart) continue;
        best = receipt_at;
        best_apart = distance;
    }
    return best;
}

static void choose_round(const cardpay_match *match, uint64_t window_s) {
    for (uint32_t sale_at = 0; sale_at < match->viva_sales; sale_at++) {
        uint32_t receipt_at;
        if (chosen.viva[sale_at] != 0) continue;
        receipt_at = closest(match, sale_at, window_s);
        if (receipt_at == UINT32_MAX) continue;
        chosen.viva[sale_at] = (uint16_t)(receipt_at + 1u);
        chosen.fiscal[receipt_at] = (uint16_t)(sale_at + 1u);
    }
}

static bool choices_agree(const cardpay_match *match) {
    memset(&chosen, 0, sizeof chosen);
    choose_round(match, CARDPAY_MATCH_NEAR_S);
    choose_round(match, CARDPAY_MATCH_FAR_S);
    if (memcmp(chosen.viva, match->viva_pair, sizeof chosen.viva) != 0) return false;
    return memcmp(chosen.fiscal, match->fiscal_pair, sizeof chosen.fiscal) == 0;
}

static bool empty_lists(const cardpay_match *match) {
    return match->viva_sales == 0 && match->fiscal_receipts == 0 && match->matched_near == 0 &&
           match->matched_far == 0 && match->viva_left == 0 && match->fiscal_left == 0 && match->truncated == 0;
}

static bool whole(const model_night *night) {
    if (night->night <= night->bank->frozen_up_to_night) return false;
    return night->sales == NULL || night->night > night->sales->frozen_up_to_night;
}

static bool lists_agree(const model_night *night, const cardpay_match *match) {
    bool cut = false;
    uint32_t count = till_sales(night);
    bool viva_cut = count > CARDPAY_NIGHT_SALES_MAX;
    if (!viva_list_agrees(night, match, count)) return false;
    if (night->sales == NULL) return match->fiscal_receipts == 0 && match->truncated == (viva_cut ? 1 : 0);
    if (!fiscal_list_agrees(night, match, &cut)) return false;
    return match->truncated == (viva_cut || cut ? 1 : 0);
}

bool model_match_agrees(const model_night *night, const cardpay_match *match) {
    if (!flags_agree(night, match) || !totals_agree(night, match)) return false;
    if (!whole(night)) return empty_lists(match);
    if (!lists_agree(night, match)) return false;
    return viva_pairs_agree(match) && fiscal_pairs_agree(match) && choices_agree(match);
}

static bool gap_is_open(const model_night *night) {
    if (night->night < BANK_DAY_MIN || night->night > BANK_DAY_MAX) return false;
    return viva_final(night) && fiscal_final(night);
}

bool model_gap_agrees(const model_night *night, bool raised, int64_t gap) {
    const money_bank_night *viva = viva_night(night);
    const money_sales_shared_night *fiscal = fiscal_night(night);
    int64_t viva_cents = viva == NULL ? 0 : viva->amount_cents;
    int64_t fiscal_cents = fiscal == NULL ? 0 : fiscal->card_cents;
    int64_t expected;
    if (!gap_is_open(night) || (viva == NULL && fiscal == NULL)) return !raised && gap == 0;
    expected = model_minus(viva_cents, fiscal_cents);
    return gap == expected && raised == (expected > CARDPAY_GAP_MIN_CENTS);
}
