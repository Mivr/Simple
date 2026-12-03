#include "systems/money/bank/wallet/src/wallet_glue.h"

static core_str_t no_text(void) {
    core_str_t empty = {0};
    return empty;
}

size_t wallet_balances(const wallet_book *book, const bank_wallet_balance **out, size_t cap) {
    size_t count;
    uint32_t used;
    if (book == NULL || out == NULL || cap == 0) return 0;
    used = wallet_wallets_used(book);
    for (count = 0; count < used && count < cap; count++) out[count] = &book->wallets[count];
    return count;
}

const bank_wallet_balance *wallet_primary(const wallet_book *book, uint16_t currency) {
    const bank_wallet_balance *lowest = NULL;
    uint32_t used;
    if (book == NULL) return NULL;
    used = wallet_wallets_used(book);
    for (uint32_t index = 0; index < used; index++) {
        if (book->wallets[index].currency != currency) continue;
        if (book->wallets[index].primary == 1) return &book->wallets[index];
        if (lowest == NULL) lowest = &book->wallets[index];
    }
    return lowest;
}

const wallet_payee *wallet_payee_find(const wallet_book *book, const uint8_t account[BANK_ID_BYTES]) {
    uint32_t place = 0;
    if (book == NULL || account == NULL || !wallet_find_payee(book, account, &place)) return NULL;
    return &book->payees[place];
}

static bool iban_matches(const wallet_payee *payee, core_str_t iban) {
    if ((payee->flags & BANK_BENEFICIARY_GONE) != 0) return false;
    return wallet_text_order(wallet_payee_iban(payee), iban) == 0;
}

const wallet_payee *wallet_payee_by_iban(const wallet_book *book, core_str_t iban) {
    const wallet_payee *archived = NULL;
    uint32_t used;
    if (book == NULL || iban.ptr == NULL || iban.len == 0) return NULL;
    used = wallet_payees_used(book);
    for (uint32_t index = 0; index < used; index++) {
        const wallet_payee *payee = &book->payees[index];
        if (!iban_matches(payee, iban)) continue;
        if ((payee->flags & BANK_BENEFICIARY_ARCHIVED) == 0) return payee;
        if (archived == NULL) archived = payee;
    }
    return archived;
}

core_str_t wallet_payee_name(const wallet_payee *payee) {
    if (payee == NULL) return no_text();
    return wallet_payee_text(payee, BANK_NAME_BENEFICIARY);
}

core_str_t wallet_payee_friendly(const wallet_payee *payee) {
    if (payee == NULL) return no_text();
    return wallet_payee_text(payee, BANK_NAME_FRIENDLY);
}

core_str_t wallet_payee_iban(const wallet_payee *payee) {
    core_str_t iban;
    if (payee == NULL) return no_text();
    iban.ptr = payee->iban;
    iban.len = payee->iban_len < BANK_IBAN_MAX ? payee->iban_len : BANK_IBAN_MAX;
    return iban;
}

uint32_t wallet_txn_count(const wallet_book *book) {
    return book == NULL ? 0 : wallet_txns_used(book);
}

int64_t wallet_newest_txn_utc(const wallet_book *book) {
    return book == NULL ? 0 : book->newest_txn_utc;
}
