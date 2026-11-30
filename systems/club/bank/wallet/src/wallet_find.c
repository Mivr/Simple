#include "systems/club/bank/wallet/src/wallet_internal.h"

static uint32_t at_most(uint32_t count, uint32_t cap) { return count < cap ? count : cap; }

uint32_t wallet_wallets_used(const wallet_slice_t *wallet) { return at_most(wallet->n_wallets, WALLET_WALLETS_CAP); }

uint32_t wallet_payees_used(const wallet_slice_t *wallet) {
    return at_most(wallet->n_payees, WALLET_BENEFICIARIES_CAP);
}

uint32_t wallet_txns_used(const wallet_slice_t *wallet) { return at_most(wallet->n_txns, WALLET_TXNS_CAP); }

bool wallet_find_balance(const wallet_slice_t *wallet, uint64_t wallet_id, uint32_t *place) {
    uint32_t used = wallet_wallets_used(wallet);
    uint32_t index;
    for (index = 0; index < used; index++) {
        if (wallet->wallets[index].wallet == wallet_id) {
            *place = index;
            return true;
        }
        if (wallet->wallets[index].wallet > wallet_id) break;
    }
    *place = index;
    return false;
}

bool wallet_find_payee(const wallet_slice_t *wallet, const uint8_t account[CLUB_ID_BYTES], uint32_t *place) {
    uint32_t low = 0;
    uint32_t high = wallet_payees_used(wallet);
    uint32_t middle;
    int order;
    while (low < high) {
        middle = low + (high - low) / 2u;
        order = wallet_id_order(wallet->payees[middle].account, account);
        if (order == 0) {
            *place = middle;
            return true;
        }
        if (order < 0) {
            low = middle + 1u;
        } else {
            high = middle;
        }
    }
    *place = low;
    return false;
}

bool wallet_find_txn(const wallet_slice_t *wallet, const uint8_t txn_id[CLUB_ID_BYTES], uint32_t *place) {
    uint32_t used = wallet_txns_used(wallet);
    uint32_t index;
    for (index = 0; index < used; index++) {
        if (wallet_id_order(wallet->txns[index].txn_id, txn_id) == 0) {
            *place = index;
            return true;
        }
    }
    return false;
}

static core_str_t text_of(const char *text, uint8_t len, size_t cap) {
    core_str_t view = {text, len < cap ? len : cap};
    return view;
}

core_str_t wallet_payee_text(const wallet_payee_t *payee, uint8_t field) {
    if (field == WALLET_NAME_FRIENDLY) return text_of(payee->friendly, payee->friendly_len, WALLET_NAME_MAX);
    return text_of(payee->name, payee->name_len, WALLET_NAME_MAX);
}
