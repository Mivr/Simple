#ifndef SYSTEMS_MONEY_BANK_CARDPAY_TESTS_CARDPAY_BENCH_H
#define SYSTEMS_MONEY_BANK_CARDPAY_TESTS_CARDPAY_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/bank/cardpay/cardpay.h"

enum {
    BENCH_NIGHT = 20792,
    BENCH_EVENING_S = 36000,
    BENCH_SYSTEM = 2,
    BENCH_NOW = 1795000000,
    BENCH_STEP_FAILED = 1000,
    BENCH_NO_KIND = 0xFFFF,
    BENCH_MICROSECONDS = 1000000,
    BENCH_TERMINAL = 16001
};

bool cardpay_bench_open(void);
evtest_kit *cardpay_bench_kit(void);
const money_bank_bank *cardpay_bench_bank(void);
bool cardpay_bench_preset(const money_bank_bank *image);
void cardpay_bench_refusing(bool value);
void cardpay_bench_set_time(int64_t time_us);
bool cardpay_bench_refold_same(void);

uint32_t cardpay_bench_send(uint16_t kind, const void *payload, uint32_t bytes);
uint32_t cardpay_bench_put_sale(const bank_cardpay_sale *sale);
unsigned bench_put_mark(int64_t up_to_utc);
bool bench_seed(uint16_t kind, const void *payload, uint32_t bytes);
bool bench_seed_sale(const bank_cardpay_sale *sale);
bool bench_seed_mark(int64_t up_to_utc);

uint32_t cardpay_bench_outputs(void);
uint16_t cardpay_bench_kind(uint32_t index);
int64_t cardpay_bench_time(uint32_t index);
const unsigned char *cardpay_bench_payload(uint32_t index);
bank_cardpay_rejected cardpay_bench_rejected(void);
bank_cardpay_sale bench_sale_out(void);
bool cardpay_bench_refused_with(uint32_t emitted, uint8_t reason);

int64_t cardpay_bench_start(int32_t night);
int64_t bench_evening(int32_t night);
void cardpay_bench_id(uint8_t sale_id[BANK_ID_BYTES], uint32_t number);
bank_cardpay_sale bench_sale_at(uint32_t number, int64_t ins_utc, int32_t amount_cents);
bank_cardpay_sale cardpay_bench_sale(uint32_t number, int32_t night, int32_t amount_cents);

#endif
