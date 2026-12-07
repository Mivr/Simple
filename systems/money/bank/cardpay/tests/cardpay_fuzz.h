#ifndef SYSTEMS_MONEY_BANK_CARDPAY_TESTS_CARDPAY_FUZZ_H
#define SYSTEMS_MONEY_BANK_CARDPAY_TESTS_CARDPAY_FUZZ_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/bank/cardpay/tests/cardpay_direct.h"

enum { FUZZ_SEED_BYTES = 16, FUZZ_RECORD_BYTES = 64, FUZZ_PRELUDES = 9, FUZZ_IDS = 6 };

typedef struct fuzz_record {
    uint16_t kind;
    uint32_t length;
    bool for_bank;
    _Alignas(8) unsigned char bytes[FUZZ_RECORD_BYTES];
} fuzz_record;

void cardpay_fuzz_prelude(money_bank_bank *bank, money_sales_shared_sales *sales, uint8_t selector);
void cardpay_fuzz_stored(const uint8_t *seed, fuzz_record *record);
void cardpay_fuzz_input(const uint8_t *seed, fuzz_record *record);
int32_t cardpay_fuzz_night(uint8_t selector);

#endif
