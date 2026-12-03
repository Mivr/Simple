#include <string.h>

#include "systems/outside/shared/outside_money/src/outside_money_glue.h"
#include "systems/outside/shared/outside_money/src/outside_money_part.h"

static bool card_needs_room(const outside_money_card *card, int32_t night) {
    uint32_t used = outside_money_used(card->n_nights, OUTSIDE_MONEY_CARD_NIGHTS_CAP);
    return used >= OUTSIDE_MONEY_CARD_NIGHTS_CAP && !outside_money_night_held(card->nights, used, night);
}

void outside_money_money_on_cardpay_sale_set(outside_money_money *state, const ev_head *head, const bank_cardpay_sale *event) {
    outside_money_card *card = &state->card;
    (void)head;
    if (!outside_money_sale_valid(event) || card_needs_room(card, event->night)) {
        card->n_rejected = outside_money_up(card->n_rejected);
        return;
    }
    outside_money_night_insert(card->nights, &card->n_nights, OUTSIDE_MONEY_CARD_NIGHTS_CAP, event->night);
    if (event->ins_utc > card->newest_utc) card->newest_utc = event->ins_utc;
}

void outside_money_money_on_cardpay_taken_up_to(outside_money_money *state, const ev_head *head, const bank_cardpay_mark *event) {
    (void)head;
    if (!outside_money_card_mark_valid(event)) {
        state->card.n_rejected = outside_money_up(state->card.n_rejected);
        return;
    }
    if (event->up_to_utc > state->card.taken_up_to_utc) state->card.taken_up_to_utc = event->up_to_utc;
}

static bool find_balance(const outside_money_wallet *wallet, uint64_t number, uint32_t *place) {
    uint32_t used = outside_money_used(wallet->n_wallets, OUTSIDE_MONEY_WALLETS_CAP);
    uint32_t index;
    for (index = 0; index < used; index++) {
        if (wallet->wallets[index].wallet == number) break;
        if (wallet->wallets[index].wallet > number) break;
    }
    *place = index;
    return index < used && wallet->wallets[index].wallet == number;
}

void outside_money_money_on_wallet_balance_set(outside_money_money *state, const ev_head *head, const bank_wallet_balance *event) {
    outside_money_wallet *wallet = &state->wallet;
    uint32_t used = outside_money_used(wallet->n_wallets, OUTSIDE_MONEY_WALLETS_CAP);
    uint32_t place = 0;
    (void)head;
    if (!outside_money_balance_valid(event)) {
        wallet->n_rejected = outside_money_up(wallet->n_rejected);
        return;
    }
    if (find_balance(wallet, event->wallet, &place)) {
        wallet->wallets[place] = *event;
        return;
    }
    if (used >= OUTSIDE_MONEY_WALLETS_CAP) {
        wallet->n_rejected = outside_money_up(wallet->n_rejected);
        return;
    }
    memmove(&wallet->wallets[place + 1u], &wallet->wallets[place], (used - place) * sizeof wallet->wallets[0]);
    wallet->wallets[place] = *event;
    wallet->n_wallets = used + 1u;
}

void outside_money_money_on_wallet_txn_set(outside_money_money *state, const ev_head *head, const bank_wallet_txn *event) {
    (void)head;
    if (!outside_money_txn_valid(event)) {
        state->wallet.n_rejected = outside_money_up(state->wallet.n_rejected);
        return;
    }
    if (event->created_utc > state->wallet.newest_txn_utc) state->wallet.newest_txn_utc = event->created_utc;
}

int64_t outside_money_card_newest_utc(const outside_money_money *state) {
    return state == NULL ? 0 : state->card.newest_utc;
}

int64_t outside_money_card_taken_up_to(const outside_money_money *state) {
    return state == NULL ? 0 : state->card.taken_up_to_utc;
}

const bank_wallet_balance *outside_money_wallet_primary(const outside_money_money *state, uint16_t currency) {
    const bank_wallet_balance *lowest = NULL;
    if (state == NULL) return NULL;
    uint32_t used = outside_money_used(state->wallet.n_wallets, OUTSIDE_MONEY_WALLETS_CAP);
    for (uint32_t index = 0; index < used; index++) {
        const bank_wallet_balance *balance = &state->wallet.wallets[index];
        if (balance->currency != currency) continue;
        if (balance->primary == 1) return balance;
        if (lowest == NULL) lowest = balance;
    }
    return lowest;
}

int64_t outside_money_wallet_newest_txn_utc(const outside_money_money *state) {
    return state == NULL ? 0 : state->wallet.newest_txn_utc;
}
