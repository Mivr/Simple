#include <string.h>

#include "systems/money/bank/wallet/tests/wallet_model.h"

void model_add_fact(model_result *result, uint16_t kind, const void *bytes, uint32_t length) {
    model_fact *fact = &result->facts[result->count++];
    fact->kind = kind;
    fact->length = length;
    memcpy(fact->bytes, bytes, length);
}

void model_add_rejected(model_result *result, const uint8_t *record, uint8_t command, uint8_t reason) {
    bank_wallet_rejected rejected;
    memset(&rejected, 0, sizeof rejected);
    if (record != NULL) memcpy(rejected.record, record, BANK_ID_BYTES);
    rejected.command = command;
    rejected.reason = reason;
    model_add_fact(result, BANK_WALLET_REJECTED, &rejected, sizeof rejected);
}

static bool balance_unchanged(const bank_wallet_balance *held, const bank_wallet_balance *balance) {
    bool same = held->amount_cents == balance->amount_cents && held->available_cents == balance->available_cents;
    same = same && held->overdraft_cents == balance->overdraft_cents && held->currency == balance->currency;
    return same && held->primary == balance->primary;
}

static void decide_balance(const wallet_book *book, const bank_wallet_balance *balance, model_result *result) {
    uint32_t place = 0;
    uint8_t problem = model_balance_problem(balance);
    bool known = model_find_wallet(book, balance->wallet, &place);
    if (problem == 0 && !known && model_used(book->n_wallets, WALLET_WALLETS_CAP) == WALLET_WALLETS_CAP) {
        problem = BANK_WALLET_REJECT_FULL;
    }
    if (problem != 0) {
        model_add_rejected(result, NULL, BANK_WALLET_COMMAND_PUT_BALANCE, problem);
        return;
    }
    if (known && balance_unchanged(&book->wallets[place], balance)) return;
    model_add_fact(result, BANK_WALLET_BALANCE_SET, balance, sizeof *balance);
}

static bool name_unchanged(const wallet_payee *payee, const bank_wallet_name *name) {
    bool friendly = name->field == BANK_NAME_FRIENDLY;
    size_t held_length = friendly ? payee->friendly_len : payee->name_len;
    const char *held = friendly ? payee->friendly : payee->name;
    uint8_t cut_bit = friendly ? BANK_BENEFICIARY_FRIENDLY_CUT : BANK_BENEFICIARY_NAME_CUT;
    bool same_cut = ((payee->flags & cut_bit) != 0) == (name->flags == 1);
    if (held_length > BANK_NAME_MAX) held_length = BANK_NAME_MAX;
    return same_cut && held_length == name->len && memcmp(held, name->text, held_length) == 0;
}

static void decide_name(const wallet_book *book, const bank_wallet_name *name, model_result *result) {
    uint32_t place = 0;
    uint8_t problem = model_name_problem(name);
    if (problem == 0 && !model_find_payee(book, name->account, &place)) problem = BANK_WALLET_REJECT_UNKNOWN;
    if (problem != 0) {
        model_add_rejected(result, name->account, BANK_WALLET_COMMAND_PUT_BENEFICIARY_NAME, problem);
        return;
    }
    if (name_unchanged(&book->payees[place], name)) return;
    model_add_fact(result, BANK_WALLET_BENEFICIARY_NAMED, name, sizeof *name);
}

static void decide_txn(const wallet_book *book, const bank_wallet_txn *txn, model_result *result) {
    uint32_t place = 0;
    uint8_t problem = model_txn_problem(txn);
    if (problem != 0) {
        model_add_rejected(result, txn->txn_id, BANK_WALLET_COMMAND_PUT_TXN, problem);
        return;
    }
    if (model_find_txn(book, txn->txn_id, &place) && memcmp(&book->txns[place], txn, sizeof *txn) == 0) return;
    model_add_fact(result, BANK_WALLET_TXN_SET, txn, sizeof *txn);
}

void wallet_model_decide(const wallet_book *book, uint16_t kind, const unsigned char *payload, model_result *result) {
    bank_wallet_balance balance;
    bank_wallet_beneficiary beneficiary;
    bank_wallet_name name;
    bank_wallet_txn txn;
    result->count = 0;
    if (kind == BANK_WALLET_PUT_BALANCE) {
        memcpy(&balance, payload, sizeof balance);
        decide_balance(book, &balance, result);
    } else if (kind == BANK_WALLET_PUT_BENEFICIARY) {
        memcpy(&beneficiary, payload, sizeof beneficiary);
        model_decide_beneficiary(book, &beneficiary, result);
    } else if (kind == BANK_WALLET_PUT_BENEFICIARY_NAME) {
        memcpy(&name, payload, sizeof name);
        decide_name(book, &name, result);
    } else if (kind == BANK_WALLET_PUT_TXN) {
        memcpy(&txn, payload, sizeof txn);
        decide_txn(book, &txn, result);
    }
}
