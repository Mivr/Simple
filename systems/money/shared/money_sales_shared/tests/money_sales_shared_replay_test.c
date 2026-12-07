#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_sales_shared/tests/money_sales_shared_bench.h"

enum {
    NIGHT = BENCH_NIGHT,
    EARLIER_NIGHT = BENCH_NIGHT - 1,
    DECEMBER_FIRST = 20788,
    RECEIPT_BYTES = 40,
    TOTALS_BYTES = 24,
    MARK_BYTES = 8,
    REJECTED_BYTES = 16,
    DOOR = MONEY_SALES_SHARED_LANE_DOOR,
    BAR = MONEY_SALES_SHARED_LANE_BAR,
    START_DAY = MONEY_SALES_SHARED_PART_START_DAY,
    AFTER_MIDNIGHT = MONEY_SALES_SHARED_PART_AFTER_MIDNIGHT
};

typedef struct logged_receipt {
    uint32_t receipt;
    int32_t night;
    int64_t after_start_s;
    int32_t cash;
    int32_t card;
    int32_t other;
    int32_t tip;
    uint8_t reg;
    uint8_t status;
    uint8_t kind;
} logged_receipt;

static money_sales_shared_sales first_run;

static const logged_receipt receipts[] = {
    {301, NIGHT, 3600, 2000, 0, 0, 0, MONEY_REG_DOOR, MONEY_RECEIPT_COMPLETE, MONEY_RECEIPT_SALE},
    {302, NIGHT, 43199, 1200, 3400, 0, 150, MONEY_REG_BAR, MONEY_RECEIPT_COMPLETE, MONEY_RECEIPT_SALE},
    {303, NIGHT, 43200, 0, 3400, 0, 150, MONEY_REG_BAR, MONEY_RECEIPT_COMPLETE, MONEY_RECEIPT_SALE},
    {304, NIGHT, 50000, 800, 0, 0, 0, MONEY_REG_BAR, MONEY_RECEIPT_COMPLETE, MONEY_RECEIPT_REFUND},
    {305, NIGHT, 0, 1200, 3400, 0, 150, MONEY_REG_BAR, MONEY_RECEIPT_OPEN, MONEY_RECEIPT_SALE},
    {302, NIGHT, 43199, 1000, 0, 0, 0, MONEY_REG_BAR, MONEY_RECEIPT_COMPLETE, MONEY_RECEIPT_SALE},
    {306, EARLIER_NIGHT, 7200, 1500, 0, 0, 0, MONEY_REG_BAR, MONEY_RECEIPT_COMPLETE, MONEY_RECEIPT_SALE},
};

static void put_le(uint8_t *bytes, size_t place, uint64_t value, size_t width) {
    for (size_t shift = 0; shift < width; shift++) bytes[place + shift] = (uint8_t)(value >> (8u * shift));
}

static evtest_rc fold_receipt(const logged_receipt *logged) {
    uint8_t bytes[RECEIPT_BYTES];
    bool complete = logged->status == MONEY_RECEIPT_COMPLETE;
    int64_t complete_utc = complete ? sales_shared_bench_start(logged->night) + logged->after_start_s : 0;
    memset(bytes, 0, sizeof bytes);
    put_le(bytes, 0, logged->receipt, 4);
    put_le(bytes, 4, (uint32_t)logged->night, 4);
    put_le(bytes, 8, (uint64_t)complete_utc, 8);
    put_le(bytes, 16, (uint32_t)logged->cash, 4);
    put_le(bytes, 20, (uint32_t)logged->card, 4);
    put_le(bytes, 24, (uint32_t)logged->other, 4);
    put_le(bytes, 28, (uint32_t)logged->tip, 4);
    bytes[32] = logged->reg;
    bytes[33] = logged->status;
    bytes[34] = logged->kind;
    return sales_shared_bench_fold(MONEY_SALES_RECEIPT_SET, bytes, sizeof bytes, true);
}

static evtest_rc fold_totals(uint16_t kind, int32_t night, int64_t bar, int64_t door) {
    uint8_t bytes[TOTALS_BYTES];
    memset(bytes, 0, sizeof bytes);
    put_le(bytes, 0, (uint32_t)night, 4);
    put_le(bytes, 8, (uint64_t)bar, 8);
    put_le(bytes, 16, (uint64_t)door, 8);
    return sales_shared_bench_fold(kind, bytes, sizeof bytes, true);
}

static evtest_rc fold_rejected(uint32_t receipt, int32_t night, uint8_t reason) {
    uint8_t bytes[REJECTED_BYTES];
    memset(bytes, 0, sizeof bytes);
    put_le(bytes, 0, receipt, 4);
    put_le(bytes, 4, (uint32_t)night, 4);
    put_le(bytes, 8, MONEY_SALES_COMMAND_RECEIPT, 2);
    bytes[10] = reason;
    return sales_shared_bench_fold(MONEY_SALES_REJECTED, bytes, sizeof bytes, true);
}

static bool replay_the_old_log(void) {
    uint8_t mark[MARK_BYTES];
    bool replayed = sales_shared_bench_open() && fold_totals(MONEY_SALES_NIGHT_TOTALS_SET, EARLIER_NIGHT, 50000, 20000) == EVTEST_OK;
    for (uint32_t index = 0; index < 6; index++) replayed = replayed && fold_receipt(&receipts[index]) == EVTEST_OK;
    replayed = replayed && fold_totals(MONEY_SALES_NIGHT_TOTALS_DROPPED, EARLIER_NIGHT, 50000, 20000) == EVTEST_OK;
    replayed = replayed && fold_receipt(&receipts[6]) == EVTEST_OK;
    replayed = replayed && fold_rejected(9, EARLIER_NIGHT, MONEY_SALES_SHARED_REJECT_TOO_OLD) == EVTEST_OK;
    put_le(mark, 0, (uint64_t)sales_shared_bench_start(NIGHT + 1), 8);
    return replayed && sales_shared_bench_fold(MONEY_SALES_TAKEN_UP_TO, mark, sizeof mark, true) == EVTEST_OK;
}

static void t_an_old_log_replays_without_new_effects(ctest_t *test) {
    CHECK(test, replay_the_old_log());
    CHECK_EQ_U64(test, bench_sales()->n_rejected, 1);
    CHECK_EQ_U64(test, bench_sales()->n_kept, 6);
    CHECK_EQ_I64(test, money_sales_shared_taken_up_to(bench_sales()), sales_shared_bench_start(NIGHT + 1));
}

static void t_an_old_log_gives_the_old_night_totals(ctest_t *test) {
    const money_sales_shared_night *night;
    CHECK(test, replay_the_old_log());
    night = money_sales_shared_night_of(bench_sales(), NIGHT);
    CHECK(test, night != NULL);
    CHECK_EQ_U64(test, night->source, MONEY_SOURCE_RECEIPTS);
    CHECK_EQ_U64(test, night->receipts, 3);
    CHECK_EQ_U64(test, night->refunds, 1);
    CHECK_EQ_U64(test, night->open, 1);
    CHECK_EQ_U64(test, night->voided, 0);
    CHECK_EQ_I64(test, night->door_cents, 2000);
    CHECK_EQ_I64(test, night->bar_cents, 3450);
    CHECK_EQ_I64(test, night->other_reg_cents, 0);
    CHECK_EQ_I64(test, night->cash_cents, 2200);
    CHECK_EQ_I64(test, night->card_cents, 3400);
    CHECK_EQ_I64(test, night->tip_cents, 150);
    CHECK_EQ_I64(test, night->open_cents, 4600);
    CHECK(test, money_sales_shared_night_final(bench_sales(), NIGHT));
}

static void t_an_old_log_keeps_the_dropped_totals_night(ctest_t *test) {
    const money_sales_shared_night *night;
    CHECK(test, replay_the_old_log());
    night = money_sales_shared_night_of(bench_sales(), EARLIER_NIGHT);
    CHECK(test, night != NULL);
    CHECK_EQ_U64(test, night->source, MONEY_SOURCE_RECEIPTS);
    CHECK_EQ_U64(test, night->totals_dropped, 1);
    CHECK_EQ_U64(test, night->refused, 1);
    CHECK_EQ_U64(test, night->receipts, 1);
    CHECK_EQ_I64(test, night->bar_cents, 1500);
    CHECK_EQ_I64(test, night->door_cents, 0);
}

static void t_an_old_log_replays_to_the_same_bytes_twice(ctest_t *test) {
    CHECK(test, replay_the_old_log());
    memcpy(&first_run, bench_sales(), sizeof first_run);
    CHECK(test, replay_the_old_log());
    CHECK_EQ_MEM(test, bench_sales(), sizeof first_run, &first_run, sizeof first_run);
    CHECK(test, sales_shared_bench_refold());
    CHECK_EQ_MEM(test, bench_sales(), sizeof first_run, &first_run, sizeof first_run);
}

static void t_an_old_log_fills_the_split_by_midnight(ctest_t *test) {
    const money_sales_shared_night *night;
    CHECK(test, replay_the_old_log());
    night = money_sales_shared_night_of(bench_sales(), NIGHT);
    CHECK_EQ_I64(test, night->split[DOOR][START_DAY].cash_cents, 2000);
    CHECK_EQ_I64(test, night->split[DOOR][AFTER_MIDNIGHT].cash_cents, 0);
    CHECK_EQ_I64(test, night->split[BAR][START_DAY].cash_cents, 1000);
    CHECK_EQ_I64(test, night->split[BAR][START_DAY].card_cents, 0);
    CHECK_EQ_I64(test, night->split[BAR][AFTER_MIDNIGHT].cash_cents, -800);
    CHECK_EQ_I64(test, night->split[BAR][AFTER_MIDNIGHT].card_cents, 3400);
    CHECK_EQ_I64(test, night->split[BAR][AFTER_MIDNIGHT].tip_cents, 150);
    CHECK_EQ_I64(test, night->split[BAR][AFTER_MIDNIGHT].refund_cents, 800);
}

static void t_an_old_log_fills_the_hours(ctest_t *test) {
    money_sales_hour hours[MONEY_SALES_SHARED_HOURS];
    CHECK(test, replay_the_old_log());
    CHECK(test, money_sales_shared_night_hours(bench_sales(), NIGHT, MONEY_REG_DOOR, hours));
    CHECK_EQ_U64(test, hours[1].receipts, 1);
    CHECK_EQ_I64(test, hours[1].cents, 2000);
    CHECK(test, money_sales_shared_night_hours(bench_sales(), NIGHT, MONEY_REG_BAR, hours));
    CHECK_EQ_U64(test, hours[11].receipts, 1);
    CHECK_EQ_I64(test, hours[11].cents, 1000);
    CHECK_EQ_U64(test, hours[12].receipts, 1);
    CHECK_EQ_I64(test, hours[12].cents, 3250);
    CHECK_EQ_U64(test, hours[13].receipts, 0);
    CHECK_EQ_I64(test, hours[13].cents, -800);
    CHECK_EQ_U64(test, hours[0].receipts, 0);
}

static void t_an_old_log_gives_the_month_of_each_register(ctest_t *test) {
    money_sales_shared_month month;
    CHECK(test, replay_the_old_log());
    CHECK(test, money_sales_shared_month_register(bench_sales(), MONEY_REG_BAR, DECEMBER_FIRST, &month));
    CHECK_EQ_I64(test, month.cash_cents, 1500 + 1000 - 800);
    CHECK_EQ_I64(test, month.card_cents, 3400);
    CHECK_EQ_I64(test, month.tip_cents, 150);
    CHECK_EQ_I64(test, month.refund_cents, 800);
    CHECK_EQ_U64(test, month.nights, 2);
    CHECK(test, money_sales_shared_month_register(bench_sales(), MONEY_REG_DOOR, DECEMBER_FIRST, &month));
    CHECK_EQ_I64(test, month.cash_cents, 2000);
}

CTEST_SUITE("money_sales_shared_replay",
    {"an_old_log_fills_the_split_by_midnight", t_an_old_log_fills_the_split_by_midnight},
    {"an_old_log_fills_the_hours", t_an_old_log_fills_the_hours},
    {"an_old_log_gives_the_month_of_each_register", t_an_old_log_gives_the_month_of_each_register},
    {"an_old_log_replays_without_new_effects", t_an_old_log_replays_without_new_effects},
    {"an_old_log_gives_the_old_night_totals", t_an_old_log_gives_the_old_night_totals},
    {"an_old_log_keeps_the_dropped_totals_night", t_an_old_log_keeps_the_dropped_totals_night},
    {"an_old_log_replays_to_the_same_bytes_twice", t_an_old_log_replays_to_the_same_bytes_twice})
