#include <string.h>

#include "systems/money/bank/wallet/tests/wallet_model.h"

static void count_rejected(wallet_book *book) {
    if (book->n_rejected != UINT32_MAX) book->n_rejected++;
}

static void fold_balance(wallet_book *book, const bank_wallet_balance *balance) {
    uint32_t place = 0;
    uint32_t used = model_used(book->n_wallets, WALLET_WALLETS_CAP);
    if (model_balance_problem(balance) != 0) {
        count_rejected(book);
    } else if (model_find_wallet(book, balance->wallet, &place)) {
        book->wallets[place] = *balance;
    } else if (used == WALLET_WALLETS_CAP) {
        count_rejected(book);
    } else {
        for (uint32_t index = used; index > place; index--) book->wallets[index] = book->wallets[index - 1u];
        book->wallets[place] = *balance;
        book->n_wallets = used + 1u;
    }
}

static void take_beneficiary(wallet_payee *payee, const bank_wallet_beneficiary *beneficiary) {
    uint8_t kept_cuts = (uint8_t)(payee->flags & (BANK_BENEFICIARY_NAME_CUT | BANK_BENEFICIARY_FRIENDLY_CUT));
    memcpy(payee->account, beneficiary->account, BANK_ID_BYTES);
    memcpy(payee->iban, beneficiary->iban, BANK_IBAN_MAX);
    payee->iban_len = beneficiary->iban_len;
    payee->currency = beneficiary->currency;
    payee->flags = (uint8_t)(kept_cuts | (beneficiary->flags & 3u));
}

static void fold_beneficiary(wallet_book *book, const bank_wallet_beneficiary *beneficiary) {
    uint32_t place = 0;
    uint32_t used = model_used(book->n_payees, WALLET_PAYEES_CAP);
    if (wallet_model_zero(beneficiary->account, BANK_ID_BYTES) || model_beneficiary_problem(beneficiary, 3) != 0) {
        count_rejected(book);
        return;
    }
    if (!model_find_payee(book, beneficiary->account, &place)) {
        if (used == WALLET_PAYEES_CAP) {
            count_rejected(book);
            return;
        }
        for (uint32_t index = used; index > place; index--) book->payees[index] = book->payees[index - 1u];
        memset(&book->payees[place], 0, sizeof book->payees[place]);
        book->n_payees = used + 1u;
    }
    take_beneficiary(&book->payees[place], beneficiary);
}

static void fold_name(wallet_book *book, const bank_wallet_name *name) {
    uint32_t place = 0;
    wallet_payee *payee;
    bool friendly = name->field == BANK_NAME_FRIENDLY;
    uint8_t cut_bit = friendly ? BANK_BENEFICIARY_FRIENDLY_CUT : BANK_BENEFICIARY_NAME_CUT;
    if (model_name_problem(name) != 0 || !model_find_payee(book, name->account, &place)) {
        count_rejected(book);
        return;
    }
    payee = &book->payees[place];
    memset(friendly ? payee->friendly : payee->name, 0, BANK_NAME_MAX);
    memcpy(friendly ? payee->friendly : payee->name, name->text, name->len);
    if (friendly) payee->friendly_len = name->len;
    else payee->name_len = name->len;
    payee->flags = (uint8_t)(name->flags == 1 ? payee->flags | cut_bit : payee->flags & ~cut_bit);
}

static void fold_txn(wallet_book *book, const bank_wallet_txn *txn) {
    uint32_t place = 0;
    uint32_t slot = book->txn_next < WALLET_TXNS_CAP ? book->txn_next : 0;
    if (model_txn_problem(txn) != 0) {
        count_rejected(book);
        return;
    }
    if (model_find_txn(book, txn->txn_id, &place)) {
        book->txns[place] = *txn;
    } else {
        book->txns[slot] = *txn;
        book->txn_next = (slot + 1u) % WALLET_TXNS_CAP;
        if (model_used(book->n_txns, WALLET_TXNS_CAP) < WALLET_TXNS_CAP) book->n_txns = model_used(book->n_txns, WALLET_TXNS_CAP) + 1u;
        else book->n_txns = WALLET_TXNS_CAP;
    }
    if (txn->created_utc > book->newest_txn_utc) book->newest_txn_utc = txn->created_utc;
}

static void fold_balance_bytes(wallet_book *book, const unsigned char *payload) {
    bank_wallet_balance balance;
    memcpy(&balance, payload, sizeof balance);
    fold_balance(book, &balance);
}

static void fold_beneficiary_bytes(wallet_book *book, const unsigned char *payload) {
    bank_wallet_beneficiary beneficiary;
    memcpy(&beneficiary, payload, sizeof beneficiary);
    fold_beneficiary(book, &beneficiary);
}

static void fold_name_bytes(wallet_book *book, const unsigned char *payload) {
    bank_wallet_name name;
    memcpy(&name, payload, sizeof name);
    fold_name(book, &name);
}

static void fold_txn_bytes(wallet_book *book, const unsigned char *payload) {
    bank_wallet_txn txn;
    memcpy(&txn, payload, sizeof txn);
    fold_txn(book, &txn);
}

void wallet_model_fold(wallet_book *book, uint16_t kind, const unsigned char *payload) {
    if (kind == BANK_WALLET_BALANCE_SET) {
        fold_balance_bytes(book, payload);
    } else if (kind == BANK_WALLET_BENEFICIARY_SET) {
        fold_beneficiary_bytes(book, payload);
    } else if (kind == BANK_WALLET_BENEFICIARY_NAMED) {
        fold_name_bytes(book, payload);
    } else if (kind == BANK_WALLET_TXN_SET) {
        fold_txn_bytes(book, payload);
    } else if (kind == BANK_WALLET_REJECTED) {
        count_rejected(book);
    }
}
