#ifndef SYSTEMS_MONEY_BANK_CARDPAY_TESTS_CARDPAY_MODEL_H
#define SYSTEMS_MONEY_BANK_CARDPAY_TESTS_CARDPAY_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/bank/cardpay/tests/cardpay_fuzz.h"

typedef struct model_result {
    uint32_t count;
    uint16_t kind;
    uint32_t length;
    _Alignas(8) unsigned char bytes[FUZZ_RECORD_BYTES];
} model_result;

typedef struct model_night {
    const money_bank_bank *bank;
    const money_sales_shared_sales *sales;
    int32_t night;
} model_night;

void cardpay_model_decide(const money_bank_bank *bank, const fuzz_record *input, model_result *result);
int64_t model_minus(int64_t left, int64_t right);
bool model_match_agrees(const model_night *night, const cardpay_match *match);
bool model_gap_agrees(const model_night *night, bool raised, int64_t gap);

#endif
