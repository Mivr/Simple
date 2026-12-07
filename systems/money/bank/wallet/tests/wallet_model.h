#ifndef SYSTEMS_MONEY_BANK_WALLET_TESTS_WALLET_MODEL_H
#define SYSTEMS_MONEY_BANK_WALLET_TESTS_WALLET_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/bank/wallet/wallet.h"

enum { MODEL_FACTS = 8, MODEL_BYTES = 80 };

typedef struct model_fact {
    uint16_t kind;
    uint32_t length;
    unsigned char bytes[MODEL_BYTES];
} model_fact;

typedef struct model_result {
    model_fact facts[MODEL_FACTS];
    uint32_t count;
} model_result;

void model_add_fact(model_result *result, uint16_t kind, const void *bytes, uint32_t length);
void model_add_rejected(model_result *result, const uint8_t *record, uint8_t command, uint8_t reason);
void model_decide_beneficiary(const wallet_book *book, const bank_wallet_beneficiary *beneficiary, model_result *result);
void wallet_model_decide(const wallet_book *book, uint16_t kind, const unsigned char *payload, model_result *result);
void wallet_model_fold(wallet_book *book, uint16_t kind, const unsigned char *payload);

bool wallet_model_zero(const void *bytes, size_t count);
bool model_iban_valid(const char *text, size_t length);
bool model_find_wallet(const wallet_book *book, uint64_t wallet, uint32_t *place);
bool model_find_payee(const wallet_book *book, const uint8_t *account, uint32_t *place);
bool model_find_txn(const wallet_book *book, const uint8_t *txn_id, uint32_t *place);
uint32_t model_used(uint32_t count, uint32_t cap);
uint8_t model_balance_problem(const bank_wallet_balance *balance);
uint8_t model_beneficiary_problem(const bank_wallet_beneficiary *beneficiary, uint8_t allowed);
uint8_t model_name_problem(const bank_wallet_name *name);
uint8_t model_txn_problem(const bank_wallet_txn *txn);

#endif
