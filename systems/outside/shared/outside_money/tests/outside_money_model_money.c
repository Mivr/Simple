#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/shared/outside_money/tests/outside_money_model.h"

static uint32_t at_most(uint32_t count, uint32_t cap) {
    return count > cap ? cap : count;
}

static bool night_in_range(int32_t night) {
    return night >= MONEY_NIGHT_MIN && night <= MONEY_NIGHT_MAX;
}

static bool zero_bytes(const uint8_t *bytes, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

static uint32_t first_not_below(const int32_t *nights, uint32_t used, int32_t night) {
    uint32_t below = 0, span = used;
    while (span > 0) {
        uint32_t half = span / 2u;
        if (nights[below + half] < night) {
            below += half + 1u;
            span -= half + 1u;
        } else {
            span = half;
        }
    }
    return below;
}

static bool holds_night(const int32_t *nights, uint32_t used, int32_t night) {
    uint32_t place = first_not_below(nights, used, night);
    return place < used && nights[place] == night;
}

static void add_night(int32_t *nights, uint32_t *count, uint32_t cap, int32_t night) {
    uint32_t used = at_most(*count, cap);
    uint32_t place = first_not_below(nights, used, night);
    if (holds_night(nights, used, night) || used >= cap) return;
    for (uint32_t index = used; index > place; index--) nights[index] = nights[index - 1u];
    nights[place] = night;
    *count = used + 1u;
}

static bool receipt_shape_ok(const money_sales_receipt *receipt) {
    if (receipt->receipt == 0 || receipt->reg < 1 || receipt->reg > 3 || receipt->status < 1 || receipt->status > 3) return false;
    return receipt->kind >= 1 && receipt->kind <= 2 && zero_bytes(receipt->reserved, sizeof receipt->reserved);
}

static bool receipt_time_ok(const money_sales_receipt *receipt) {
    int64_t end = eutime_night_start_utc(MONEY_NIGHT_MAX + 1, OUTSIDE_MONEY_UTC_OFFSET_S);
    if (!night_in_range(receipt->night) || receipt->complete_utc < 0) return false;
    if (receipt->status != MONEY_RECEIPT_COMPLETE) return true;
    if (receipt->complete_utc == 0 || receipt->complete_utc >= end) return false;
    return eutime_night(receipt->complete_utc, OUTSIDE_MONEY_UTC_OFFSET_S) == receipt->night;
}

static bool cents_ok(int64_t cents) {
    return cents >= 0 && cents <= MONEY_RECEIPT_MAX_CENTS;
}

static bool receipt_ok(const money_sales_receipt *receipt) {
    if (!receipt_shape_ok(receipt) || !receipt_time_ok(receipt)) return false;
    if (!cents_ok(receipt->cash_cents) || !cents_ok(receipt->card_cents) || !cents_ok(receipt->other_cents)) return false;
    return cents_ok(receipt->tip_cents) && receipt->tip_cents <= receipt->cash_cents + receipt->card_cents + receipt->other_cents;
}

static uint32_t kept_slot(outside_money_sales *sales, uint32_t number) {
    for (uint32_t slot = 0; slot < OUTSIDE_MONEY_KEPT_CAP; slot++) {
        if (sales->kept[slot].receipt == number) return slot;
    }
    uint32_t slot = sales->kept_next % OUTSIDE_MONEY_KEPT_CAP;
    if (sales->kept[slot].receipt == 0 && sales->n_kept < OUTSIDE_MONEY_KEPT_CAP) sales->n_kept++;
    sales->kept_next = (slot + 1u) % OUTSIDE_MONEY_KEPT_CAP;
    return slot;
}

static void receipt_set(outside_money_sales *sales, money_sales_receipt receipt) {
    uint32_t used = at_most(sales->n_nights, OUTSIDE_MONEY_SALES_NIGHTS_CAP);
    if (receipt.status == MONEY_RECEIPT_VOID) receipt.cash_cents = receipt.card_cents = receipt.other_cents = receipt.tip_cents = 0;
    bool room = used < OUTSIDE_MONEY_SALES_NIGHTS_CAP || holds_night(sales->nights, used, receipt.night);
    if (!receipt_ok(&receipt) || !room) {
        sales->n_rejected = model_count_up(sales->n_rejected);
        return;
    }
    add_night(sales->nights, &sales->n_nights, OUTSIDE_MONEY_SALES_NIGHTS_CAP, receipt.night);
    uint32_t slot = kept_slot(sales, receipt.receipt);
    if (receipt.status != MONEY_RECEIPT_COMPLETE) receipt.complete_utc = 0;
    sales->kept[slot] = receipt;
}

static bool sale_shape_ok(const bank_cardpay_sale *sale) {
    if (zero_bytes(sale->sale_id, BANK_ID_BYTES) || sale->status < 1 || sale->status > 7) return false;
    return sale->flags <= 3 && sale->reserved == 0;
}

static bool sale_ok(const bank_cardpay_sale *sale) {
    int64_t amount = sale->amount_cents < 0 ? -(int64_t)sale->amount_cents : sale->amount_cents;
    if (!sale_shape_ok(sale) || !night_in_range(sale->night) || sale->ins_utc <= 0) return false;
    if (eutime_night(sale->ins_utc, OUTSIDE_MONEY_UTC_OFFSET_S) != sale->night || amount > BANK_SALE_MAX_CENTS) return false;
    return sale->tip_cents >= 0 && sale->tip_cents <= amount && sale->commission_cents >= 0 &&
           sale->commission_cents <= BANK_SALE_MAX_CENTS;
}

static void sale_set(outside_money_card *card, const bank_cardpay_sale *sale) {
    uint32_t used = at_most(card->n_nights, OUTSIDE_MONEY_CARD_NIGHTS_CAP);
    bool room = used < OUTSIDE_MONEY_CARD_NIGHTS_CAP || holds_night(card->nights, used, sale->night);
    if (!sale_ok(sale) || !room) {
        card->n_rejected = model_count_up(card->n_rejected);
        return;
    }
    add_night(card->nights, &card->n_nights, OUTSIDE_MONEY_CARD_NIGHTS_CAP, sale->night);
    if (sale->ins_utc > card->newest_utc) card->newest_utc = sale->ins_utc;
}

static void card_mark(outside_money_card *card, int64_t up_to) {
    if (up_to <= 0 || up_to >= eutime_night_start_utc(MONEY_NIGHT_MAX + 1, OUTSIDE_MONEY_UTC_OFFSET_S)) {
        card->n_rejected = model_count_up(card->n_rejected);
        return;
    }
    if (up_to > card->taken_up_to_utc) card->taken_up_to_utc = up_to;
}

static bool within_balance(int64_t cents) {
    return cents >= -BANK_BALANCE_MAX_CENTS && cents <= BANK_BALANCE_MAX_CENTS;
}

static bool balance_ok(const bank_wallet_balance *balance) {
    if (balance->wallet == 0 || balance->currency < 1 || balance->currency > 999 || balance->primary > 1) return false;
    if (!zero_bytes(balance->reserved, sizeof balance->reserved) || balance->changed_utc <= 0) return false;
    return within_balance(balance->amount_cents) && within_balance(balance->available_cents) && within_balance(balance->overdraft_cents);
}

static void balance_set(outside_money_wallet *wallet, const bank_wallet_balance *balance) {
    uint32_t used = at_most(wallet->n_wallets, OUTSIDE_MONEY_WALLETS_CAP);
    uint32_t place = 0;
    if (!balance_ok(balance)) {
        wallet->n_rejected = model_count_up(wallet->n_rejected);
        return;
    }
    while (place < used && wallet->wallets[place].wallet < balance->wallet) place++;
    if (place < used && wallet->wallets[place].wallet == balance->wallet) {
        wallet->wallets[place] = *balance;
        return;
    }
    if (used == OUTSIDE_MONEY_WALLETS_CAP) {
        wallet->n_rejected = model_count_up(wallet->n_rejected);
        return;
    }
    for (uint32_t index = used; index > place; index--) wallet->wallets[index] = wallet->wallets[index - 1u];
    wallet->wallets[place] = *balance;
    wallet->n_wallets = used + 1u;
}

static void txn_set(outside_money_wallet *wallet, const bank_wallet_txn *txn) {
    bool text_ok = txn->text_len <= BANK_TXN_TEXT_MAX &&
                   zero_bytes((const uint8_t *)txn->text + txn->text_len, (size_t)(BANK_TXN_TEXT_MAX - txn->text_len));
    bool valid = !zero_bytes(txn->txn_id, BANK_ID_BYTES) && txn->text_len <= BANK_TXN_TEXT_MAX && text_ok &&
              within_balance(txn->amount_cents) && within_balance(txn->balance_after_cents) && txn->created_utc > 0;
    if (!valid) {
        wallet->n_rejected = model_count_up(wallet->n_rejected);
        return;
    }
    if (txn->created_utc > wallet->newest_txn_utc) wallet->newest_txn_utc = txn->created_utc;
}

void model_money_apply(outside_money_money *model, uint16_t kind, const unsigned char *payload) {
    money_sales_receipt receipt;
    int64_t mark;
    bank_cardpay_sale sale;
    bank_wallet_balance balance;
    bank_wallet_txn txn;
    memcpy(&receipt, payload, sizeof receipt);
    memcpy(&mark, payload, sizeof mark);
    memcpy(&sale, payload, sizeof sale);
    memcpy(&balance, payload, sizeof balance);
    memcpy(&txn, payload, sizeof txn);
    if (kind == OUTSIDE_FOREIGN_MONEY_SALES_RECEIPT_SET) receipt_set(&model->sales, receipt);
    if (kind == OUTSIDE_FOREIGN_MONEY_SALES_TAKEN_UP_TO && mark > model->sales.taken_up_to_utc) model->sales.taken_up_to_utc = mark;
    if (kind == OUTSIDE_FOREIGN_BANK_CARDPAY_SALE_SET) sale_set(&model->card, &sale);
    if (kind == OUTSIDE_FOREIGN_BANK_CARDPAY_TAKEN_UP_TO) card_mark(&model->card, mark);
    if (kind == OUTSIDE_FOREIGN_BANK_WALLET_BALANCE_SET) balance_set(&model->wallet, &balance);
    if (kind == OUTSIDE_FOREIGN_BANK_WALLET_TXN_SET) txn_set(&model->wallet, &txn);
}

void outside_money_model_apply(outside_money_money *model, uint16_t kind, const unsigned char *payload) {
    if (kind >= OUTSIDE_FOREIGN_POS_GROUP_SET && kind <= OUTSIDE_FOREIGN_POS_CHANGE_FAILED) model_pos_apply(&model->pos, kind, payload);
    if (kind >= OUTSIDE_FOREIGN_POS_CATEGORY_SET && kind <= OUTSIDE_FOREIGN_POS_CATEGORY_DROPPED) {
        model_category_apply(&model->pos, kind, payload);
    }
    if (kind >= OUTSIDE_FOREIGN_POS_ITEM_SET && kind <= OUTSIDE_FOREIGN_POS_ITEM_DROPPED) model_item_apply(&model->pos, kind, payload);
    model_money_apply(model, kind, payload);
}

size_t model_open_receipts(const outside_money_sales *sales, uint32_t *out, size_t cap) {
    size_t count = 0;
    uint32_t after = 0;
    while (count < cap) {
        uint32_t best = 0;
        for (uint32_t slot = 0; slot < OUTSIDE_MONEY_KEPT_CAP; slot++) {
            uint32_t receipt = sales->kept[slot].receipt;
            bool open = receipt != 0 && sales->kept[slot].status == MONEY_RECEIPT_OPEN && receipt > after;
            if (open && (best == 0 || receipt < best)) best = receipt;
        }
        if (best == 0) break;
        out[count++] = best;
        after = best;
    }
    return count;
}

uint64_t model_primary(const outside_money_wallet *wallet, uint16_t currency) {
    uint32_t used = at_most(wallet->n_wallets, OUTSIDE_MONEY_WALLETS_CAP);
    uint64_t first = 0;
    for (uint32_t index = 0; index < used; index++) {
        if (wallet->wallets[index].currency != currency) continue;
        if (wallet->wallets[index].primary == 1) return wallet->wallets[index].wallet;
        if (first == 0) first = wallet->wallets[index].wallet;
    }
    return first;
}
