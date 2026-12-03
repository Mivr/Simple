#include "systems/money/bank/wallet/src/wallet_glue.h"

static uint32_t at_most(uint32_t count, uint32_t cap) {
    return count < cap ? count : cap;
}

uint32_t wallet_wallets_used(const wallet_book *book) {
    return at_most(book->n_wallets, WALLET_WALLETS_CAP);
}

uint32_t wallet_payees_used(const wallet_book *book) {
    return at_most(book->n_payees, WALLET_PAYEES_CAP);
}

uint32_t wallet_txns_used(const wallet_book *book) {
    return at_most(book->n_txns, WALLET_TXNS_CAP);
}

bool wallet_find_balance(const wallet_book *book, uint64_t wallet, uint32_t *place) {
    uint32_t used = wallet_wallets_used(book);
    uint32_t index;
    for (index = 0; index < used; index++) {
        if (book->wallets[index].wallet == wallet) {
            *place = index;
            return true;
        }
        if (book->wallets[index].wallet > wallet) break;
    }
    *place = index;
    return false;
}

bool wallet_find_payee(const wallet_book *book, const uint8_t account[BANK_ID_BYTES], uint32_t *place) {
    uint32_t low = 0;
    uint32_t high = wallet_payees_used(book);
    while (low < high) {
        uint32_t middle = low + (high - low) / 2u;
        int order = wallet_account_order(book->payees[middle].account, account);
        if (order == 0) {
            *place = middle;
            return true;
        }
        if (order < 0) low = middle + 1u;
        else high = middle;
    }
    *place = low;
    return false;
}

bool wallet_find_txn(const wallet_book *book, const uint8_t txn_id[BANK_ID_BYTES], uint32_t *place) {
    uint32_t used = wallet_txns_used(book);
    for (uint32_t index = 0; index < used; index++) {
        if (wallet_account_order(book->txns[index].txn_id, txn_id) == 0) {
            *place = index;
            return true;
        }
    }
    return false;
}

static core_str_t text_of(const char *text, uint8_t length, size_t cap) {
    core_str_t view = {text, length < cap ? length : cap};
    return view;
}

core_str_t wallet_payee_text(const wallet_payee *payee, uint8_t field) {
    if (field == BANK_NAME_FRIENDLY) return text_of(payee->friendly, payee->friendly_len, BANK_NAME_MAX);
    return text_of(payee->name, payee->name_len, BANK_NAME_MAX);
}
