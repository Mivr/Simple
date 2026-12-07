#ifndef SYSTEMS_OUTSIDE_SHARED_OUTSIDE_MONEY_TESTS_OUTSIDE_MONEY_BENCH_H
#define SYSTEMS_OUTSIDE_SHARED_OUTSIDE_MONEY_TESTS_OUTSIDE_MONEY_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/shared/outside_money/outside_money.h"

enum {
    BENCH_FACT_COUNT = 21,
    BENCH_FIRST_ITEM = 18,
    BENCH_SAMPLE_BYTES = 128,
    BENCH_HOT = 10,
    BENCH_SOFT = 11,
    BENCH_NEW_GROUP = 20,
    BENCH_NIGHT = 20500,
    BENCH_EUR = 978,
    BENCH_BGN = 975
};

static const int64_t BENCH_NOW = 1830000000;

typedef struct outside_money_bench_sample {
    uint16_t kind;
    uint32_t length;
    _Alignas(8) unsigned char bytes[BENCH_SAMPLE_BYTES];
} outside_money_bench_sample;

bool outside_money_bench_open(void);
bool outside_money_bench_reset(void);
evtest_kit *outside_money_bench_kit(void);
const outside_money_money *outside_money_bench_state(void);
evtest_rc outside_money_bench_preset(const outside_money_money *image);
outside_money_money *outside_money_bench_state_to_change(void);
void outside_money_bench_refusing(bool value);
evtest_rc outside_money_bench_fold(uint16_t kind, const void *bytes, uint32_t length);
evtest_rc outside_money_bench_fold_stored(uint16_t kind, const void *bytes, uint32_t length, bool stored);
void outside_money_bench_fold_direct(outside_money_money *state, uint16_t kind, const void *bytes);
evtest_rc outside_money_bench_step(uint16_t kind, const void *bytes, uint32_t length);
uint16_t outside_money_bench_kind(unsigned index);
void outside_money_bench_sample_of(unsigned index, outside_money_bench_sample *sample);
bool outside_money_bench_fold_sample(unsigned index);
bool outside_money_bench_is(core_str_t value, const char *expected);

pos_group outside_money_bench_group(uint32_t group, const char *name, uint8_t flags);
bool outside_money_bench_group_set(uint32_t group, const char *name, uint8_t flags);
bool outside_money_bench_menu(void);
bool outside_money_bench_listed(uint32_t group, int32_t order, uint8_t flags);
bool outside_money_bench_group_drop(uint16_t kind, uint32_t group);
pos_category_change_set outside_money_bench_category(uint32_t change, uint32_t group, uint8_t kind, const char *name);
bool outside_money_bench_category_set(const pos_category_change_set *change);
bool outside_money_bench_category_add(uint32_t change, const char *name);
bool outside_money_bench_category_result(uint32_t change, uint32_t group, uint32_t pos_group, uint8_t outcome);
bool outside_money_bench_failure(uint16_t kind, uint32_t change, const char *reason);

pos_change_set outside_money_bench_change(uint32_t change, uint32_t key, uint8_t kind, uint32_t group);
bool outside_money_bench_change_set(const pos_change_set *change);
bool outside_money_bench_change_named(uint32_t change, const char *name);
bool outside_money_bench_applied(uint32_t change, uint32_t key, uint32_t pos_id, uint8_t outcome);
pos_item_set outside_money_bench_item(uint32_t key, uint32_t pos_id, const char *inv);
bool outside_money_bench_item_set(const pos_item_set *item);
bool outside_money_bench_pulled(uint32_t key, uint32_t pos_id);
bool outside_money_bench_item_drop(uint16_t kind, uint32_t key);

money_sales_receipt outside_money_bench_receipt(uint32_t receipt, uint8_t status, int32_t night);
bool outside_money_bench_receipt_set(const money_sales_receipt *receipt);
bool outside_money_bench_sales_mark(int64_t up_to_utc);
bank_cardpay_sale outside_money_bench_sale(unsigned number, int64_t ins_utc);
bool outside_money_bench_sale_set(const bank_cardpay_sale *sale);
bool outside_money_bench_card_mark(int64_t up_to_utc);
bank_wallet_balance outside_money_bench_balance(uint64_t wallet, uint16_t currency, uint8_t primary);
bool outside_money_bench_balance_set(const bank_wallet_balance *balance);
bank_wallet_txn outside_money_bench_txn(unsigned number, int64_t created_utc);
bool outside_money_bench_txn_set(const bank_wallet_txn *txn);

#endif
