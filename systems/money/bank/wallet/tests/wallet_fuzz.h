#ifndef SYSTEMS_MONEY_BANK_WALLET_TESTS_WALLET_FUZZ_H
#define SYSTEMS_MONEY_BANK_WALLET_TESTS_WALLET_FUZZ_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/bank/wallet/tests/wallet_bench.h"

enum { FUZZ_SEED_BYTES = 16, FUZZ_PAYLOAD_CAP = 128, FUZZ_PRELUDES = 9 };

extern _Alignas(8) unsigned char wallet_fuzz_payload[FUZZ_PAYLOAD_CAP];

uint16_t wallet_fuzz_kind_of(uint8_t selector, bool input);
uint32_t wallet_fuzz_build(uint16_t kind, const uint8_t *seed);
int64_t wallet_fuzz_time(uint8_t selector);
void wallet_fuzz_prelude(wallet_book *image, const wallet_book *current, uint8_t selector);

#endif
