#include "systems/club/bank/wallet/src/wallet_internal.h"

static core_str_t no_text(void) {
    core_str_t empty = {0};
    return empty;
}

size_t wallet_balances(const wallet_slice_t *wallet, const wallet_balance_t **out, size_t cap) {
    uint32_t used;
    size_t count;
    if (wallet == NULL || out == NULL || cap == 0) return 0;
    used = wallet_wallets_used(wallet);
    for (count = 0; count < used && count < cap; count++) out[count] = &wallet->wallets[count];
    return count;
}

const wallet_balance_t *wallet_primary(const wallet_slice_t *wallet, uint16_t currency) {
    const wallet_balance_t *lowest = NULL;
    uint32_t used;
    uint32_t index;
    if (wallet == NULL) return NULL;
    used = wallet_wallets_used(wallet);
    for (index = 0; index < used; index++) {
        if (wallet->wallets[index].currency != currency) continue;
        if (wallet->wallets[index].primary == 1) return &wallet->wallets[index];
        if (lowest == NULL) lowest = &wallet->wallets[index];
    }
    return lowest;
}

const wallet_payee_t *wallet_payee(const wallet_slice_t *wallet, const uint8_t account[CLUB_ID_BYTES]) {
    uint32_t place = 0;
    if (wallet == NULL || account == NULL || !wallet_find_payee(wallet, account, &place)) return NULL;
    return &wallet->payees[place];
}

const wallet_payee_t *wallet_payee_by_iban(const wallet_slice_t *wallet, core_str_t iban) {
    const wallet_payee_t *archived = NULL;
    const wallet_payee_t *payee;
    uint32_t used;
    uint32_t index;
    if (wallet == NULL || iban.ptr == NULL || iban.len == 0) return NULL;
    used = wallet_payees_used(wallet);
    for (index = 0; index < used; index++) {
        payee = &wallet->payees[index];
        if ((payee->flags & WALLET_BENEFICIARY_GONE) != 0) continue;
        if (wallet_text_order(wallet_payee_iban(payee), iban) != 0) continue;
        if ((payee->flags & WALLET_BENEFICIARY_ARCHIVED) == 0) return payee;
        if (archived == NULL) archived = payee;
    }
    return archived;
}

core_str_t wallet_payee_name(const wallet_payee_t *payee) {
    if (payee == NULL) return no_text();
    return wallet_payee_text(payee, WALLET_NAME_BENEFICIARY);
}

core_str_t wallet_payee_friendly(const wallet_payee_t *payee) {
    if (payee == NULL) return no_text();
    return wallet_payee_text(payee, WALLET_NAME_FRIENDLY);
}

core_str_t wallet_payee_iban(const wallet_payee_t *payee) {
    core_str_t iban;
    if (payee == NULL) return no_text();
    iban.ptr = payee->iban;
    iban.len = payee->iban_len < WALLET_IBAN_MAX ? payee->iban_len : WALLET_IBAN_MAX;
    return iban;
}

uint32_t wallet_txn_count(const wallet_slice_t *wallet) { return wallet == NULL ? 0 : wallet->n_txns; }

int64_t wallet_newest_txn_utc(const wallet_slice_t *wallet) { return wallet == NULL ? 0 : wallet->newest_txn_utc; }
