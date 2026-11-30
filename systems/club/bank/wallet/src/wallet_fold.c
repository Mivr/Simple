#include <string.h>

#include "systems/club/bank/wallet/src/wallet_internal.h"

void wallet_count_rejected(wallet_slice_t *wallet) {
    if (wallet->n_rejected < UINT32_MAX) wallet->n_rejected++;
}

static void fold_balance(wallet_slice_t *wallet, const ev_t *event) {
    wallet_balance_t balance;
    uint32_t used = wallet_wallets_used(wallet);
    uint32_t place = 0;
    if (!ev_get(event, wallet_row(WALLET_BALANCE_SET), &balance, sizeof balance) ||
        wallet_balance_problem(&balance) != WALLET_VALID) {
        wallet_count_rejected(wallet);
        return;
    }
    if (wallet_find_balance(wallet, balance.wallet, &place)) {
        wallet->wallets[place] = balance;
        return;
    }
    if (used >= WALLET_WALLETS_CAP) {
        wallet_count_rejected(wallet);
        return;
    }
    memmove(&wallet->wallets[place + 1u], &wallet->wallets[place], (used - place) * sizeof wallet->wallets[0]);
    wallet->wallets[place] = balance;
    wallet->n_wallets = used + 1u;
}

static void ring_put(wallet_slice_t *wallet, const wallet_txn_t *txn) {
    uint32_t slot = wallet->txn_next < WALLET_TXNS_CAP ? wallet->txn_next : 0;
    uint32_t used = wallet_txns_used(wallet);
    wallet->txns[slot] = *txn;
    wallet->txn_next = (slot + 1u) % WALLET_TXNS_CAP;
    wallet->n_txns = used < WALLET_TXNS_CAP ? used + 1u : used;
}

static void fold_txn(wallet_slice_t *wallet, const ev_t *event) {
    wallet_txn_t txn;
    uint32_t place = 0;
    if (!ev_get(event, wallet_row(WALLET_TXN_SET), &txn, sizeof txn) || wallet_txn_problem(&txn) != WALLET_VALID) {
        wallet_count_rejected(wallet);
        return;
    }
    if (wallet_find_txn(wallet, txn.txn_id, &place)) {
        wallet->txns[place] = txn;
    } else {
        ring_put(wallet, &txn);
    }
    if (txn.created_utc > wallet->newest_txn_utc) wallet->newest_txn_utc = txn.created_utc;
}

void wallet_fold(void *slice, const ev_t *event) {
    wallet_slice_t *wallet = slice;
    if (wallet == NULL || event == NULL) return;
    switch (event->h.type) {
    case WALLET_BALANCE_SET: fold_balance(wallet, event); break;
    case WALLET_BENEFICIARY_SET: wallet_fold_beneficiary(wallet, event); break;
    case WALLET_BENEFICIARY_NAMED: wallet_fold_name(wallet, event); break;
    case WALLET_TXN_SET: fold_txn(wallet, event); break;
    case WALLET_REJECTED: wallet_count_rejected(wallet); break;
    default: break;
    }
}
