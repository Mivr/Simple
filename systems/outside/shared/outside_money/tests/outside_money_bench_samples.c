#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/shared/outside_money/tests/outside_money_bench.h"

typedef void (*sample_fn)(outside_money_bench_sample *sample);

static void put(outside_money_bench_sample *sample, uint16_t kind, const void *bytes, uint32_t length) {
    sample->kind = kind;
    sample->length = length;
    memcpy(sample->bytes, bytes, length);
}

static void group_set(outside_money_bench_sample *sample) {
    pos_group made = outside_money_bench_group(BENCH_HOT, "Hot drinks", 0);
    put(sample, OUTSIDE_FOREIGN_POS_GROUP_SET, &made, sizeof made);
}

static void category_set(outside_money_bench_sample *sample) {
    pos_category_set set = {.group = BENCH_HOT, .order = 3, .stand = 2};
    put(sample, OUTSIDE_FOREIGN_POS_CATEGORY_SET, &set, sizeof set);
}

static void category_change_set(outside_money_bench_sample *sample) {
    pos_category_change_set made = outside_money_bench_category(1, POS_GROUP_LOCAL + 1u, POS_CHANGE_ADD, "Nuts");
    put(sample, OUTSIDE_FOREIGN_POS_CATEGORY_CHANGE_SET, &made, sizeof made);
}

static void category_failed(outside_money_bench_sample *sample) {
    pos_failure failure = {.change = 1, .rev = 1, .reason = "locked"};
    put(sample, OUTSIDE_FOREIGN_POS_CATEGORY_FAILED, &failure, sizeof failure);
}

static void category_applied(outside_money_bench_sample *sample) {
    pos_category_applied applied = {.change = 1, .rev = 1, .group = POS_GROUP_LOCAL + 1u, .pos_group = BENCH_NEW_GROUP,
                                    .outcome = POS_APPLIED_STILL_WAITING};
    put(sample, OUTSIDE_FOREIGN_POS_CATEGORY_APPLIED, &applied, sizeof applied);
}

static void category_gone(outside_money_bench_sample *sample) {
    pos_group_id gone = {.group = BENCH_NEW_GROUP};
    put(sample, OUTSIDE_FOREIGN_POS_CATEGORY_GONE, &gone, sizeof gone);
}

static void category_dropped(outside_money_bench_sample *sample) {
    pos_group_id dropped = {.group = BENCH_NEW_GROUP};
    put(sample, OUTSIDE_FOREIGN_POS_CATEGORY_DROPPED, &dropped, sizeof dropped);
}

static void change_set(outside_money_bench_sample *sample) {
    pos_change_set made = outside_money_bench_change(1, 5, POS_CHANGE_ADD, BENCH_HOT);
    put(sample, OUTSIDE_FOREIGN_POS_CHANGE_SET, &made, sizeof made);
}

static void change_named(outside_money_bench_sample *sample) {
    pos_change_named named = {.change = 1, .name = "Tea"};
    put(sample, OUTSIDE_FOREIGN_POS_CHANGE_NAMED, &named, sizeof named);
}

static void change_failed(outside_money_bench_sample *sample) {
    pos_failure failure = {.change = 1, .rev = 1, .reason = "no"};
    put(sample, OUTSIDE_FOREIGN_POS_CHANGE_FAILED, &failure, sizeof failure);
}

static void change_applied(outside_money_bench_sample *sample) {
    pos_change_applied applied = {.change = 1, .rev = 1, .key = 5, .pos_id = 77, .outcome = POS_APPLIED_STILL_WAITING};
    put(sample, OUTSIDE_FOREIGN_POS_CHANGE_APPLIED, &applied, sizeof applied);
}

static void group_dropped(outside_money_bench_sample *sample) {
    pos_group_id dropped = {.group = BENCH_HOT};
    put(sample, OUTSIDE_FOREIGN_POS_GROUP_DROPPED, &dropped, sizeof dropped);
}

static void receipt_set(outside_money_bench_sample *sample) {
    money_sales_receipt made = outside_money_bench_receipt(1, MONEY_RECEIPT_OPEN, BENCH_NIGHT);
    put(sample, OUTSIDE_FOREIGN_MONEY_SALES_RECEIPT_SET, &made, sizeof made);
}

static void sales_mark(outside_money_bench_sample *sample) {
    money_sales_mark mark = {.up_to_utc = BENCH_NOW};
    put(sample, OUTSIDE_FOREIGN_MONEY_SALES_TAKEN_UP_TO, &mark, sizeof mark);
}

static void sale_set(outside_money_bench_sample *sample) {
    bank_cardpay_sale made = outside_money_bench_sale(1, BENCH_NOW);
    put(sample, OUTSIDE_FOREIGN_BANK_CARDPAY_SALE_SET, &made, sizeof made);
}

static void card_mark(outside_money_bench_sample *sample) {
    bank_cardpay_mark mark = {.up_to_utc = BENCH_NOW};
    put(sample, OUTSIDE_FOREIGN_BANK_CARDPAY_TAKEN_UP_TO, &mark, sizeof mark);
}

static void balance_set(outside_money_bench_sample *sample) {
    bank_wallet_balance made = outside_money_bench_balance(700, BENCH_EUR, 1);
    put(sample, OUTSIDE_FOREIGN_BANK_WALLET_BALANCE_SET, &made, sizeof made);
}

static void txn_set(outside_money_bench_sample *sample) {
    bank_wallet_txn made = outside_money_bench_txn(1, BENCH_NOW);
    put(sample, OUTSIDE_FOREIGN_BANK_WALLET_TXN_SET, &made, sizeof made);
}

static const sample_fn samples[BENCH_FACT_COUNT] = {
    group_set,      category_set,  category_change_set, category_failed, category_applied, category_gone,
    category_dropped, change_set,  change_named,        change_failed,   change_applied,   group_dropped,
    receipt_set,    sales_mark,    sale_set,            card_mark,       balance_set,      txn_set};

void outside_money_bench_sample_of(unsigned index, outside_money_bench_sample *sample) {
    memset(sample, 0, sizeof *sample);
    samples[index % BENCH_FACT_COUNT](sample);
}

bool outside_money_bench_fold_sample(unsigned index) {
    outside_money_bench_sample sample;
    outside_money_bench_sample_of(index, &sample);
    return outside_money_bench_fold(sample.kind, sample.bytes, sample.length) == EVTEST_OK;
}
