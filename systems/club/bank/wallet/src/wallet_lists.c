#include "systems/club/bank/wallet/src/wallet_internal.h"

static size_t kept_slot(size_t count, size_t cap) { return count < cap ? count : cap - 1u; }

static size_t grown(size_t count, size_t cap) { return count < cap ? count + 1u : count; }

static bool payee_before(const wallet_payee_t *left, const wallet_payee_t *right) {
    int order = wallet_text_order(wallet_payee_friendly(left), wallet_payee_friendly(right));
    if (order == 0) order = wallet_text_order(wallet_payee_name(left), wallet_payee_name(right));
    if (order == 0) order = wallet_id_order(left->account, right->account);
    return order < 0;
}

static size_t payee_insert(const wallet_payee_t **out, size_t count, size_t cap, const wallet_payee_t *payee) {
    size_t place = count;
    size_t slot;
    while (place > 0 && payee_before(payee, out[place - 1u])) place--;
    if (place >= cap) return count;
    for (slot = kept_slot(count, cap); slot > place; slot--) out[slot] = out[slot - 1u];
    out[place] = payee;
    return grown(count, cap);
}

static bool payee_listed(const wallet_payee_t *payee, bool with_archived) {
    if ((payee->flags & WALLET_BENEFICIARY_GONE) != 0) return false;
    return with_archived || (payee->flags & WALLET_BENEFICIARY_ARCHIVED) == 0;
}

size_t wallet_payees(const wallet_slice_t *wallet, bool with_archived, const wallet_payee_t **out, size_t cap) {
    uint32_t used;
    uint32_t index;
    size_t count = 0;
    if (wallet == NULL || out == NULL || cap == 0) return 0;
    used = wallet_payees_used(wallet);
    for (index = 0; index < used; index++) {
        if (payee_listed(&wallet->payees[index], with_archived)) {
            count = payee_insert(out, count, cap, &wallet->payees[index]);
        }
    }
    return count;
}

static bool txn_before(const wallet_txn_t *left, const wallet_txn_t *right) {
    if (left->created_utc != right->created_utc) return left->created_utc > right->created_utc;
    return wallet_id_order(left->txn_id, right->txn_id) < 0;
}

static size_t txn_insert(const wallet_txn_t **out, size_t count, size_t cap, const wallet_txn_t *txn) {
    size_t place = count;
    size_t slot;
    while (place > 0 && txn_before(txn, out[place - 1u])) place--;
    if (place >= cap) return count;
    for (slot = kept_slot(count, cap); slot > place; slot--) out[slot] = out[slot - 1u];
    out[place] = txn;
    return grown(count, cap);
}

size_t wallet_txns_between(const wallet_slice_t *wallet, int64_t from_utc, int64_t to_utc, const wallet_txn_t **out,
                           size_t cap) {
    const wallet_txn_t *txn;
    uint32_t used;
    uint32_t index;
    size_t count = 0;
    if (wallet == NULL || out == NULL || cap == 0) return 0;
    used = wallet_txns_used(wallet);
    for (index = 0; index < used; index++) {
        txn = &wallet->txns[index];
        if (txn->created_utc >= from_utc && txn->created_utc < to_utc) count = txn_insert(out, count, cap, txn);
    }
    return count;
}
