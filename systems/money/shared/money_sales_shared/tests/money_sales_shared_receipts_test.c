#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_sales_shared/tests/money_sales_shared_bench.h"

enum { NIGHT = BENCH_NIGHT, LISTED = 8, FACT_BYTES = 40 };

static const money_sales_shared_kept *listed[LISTED];

typedef struct timed_receipt {
    uint32_t receipt;
    int32_t night;
    uint8_t status;
    uint8_t kind;
    int64_t after_start_s;
} timed_receipt;

static void put_at(const timed_receipt *timed) {
    bench_given_receipt given = {.receipt = timed->receipt, .night = timed->night, .status = timed->status,
                                 .kind = timed->kind, .reg = MONEY_REG_BAR};
    money_sales_receipt fact = bench_receipt(&given);
    if (timed->status == MONEY_RECEIPT_COMPLETE) fact.complete_utc = sales_shared_bench_start(timed->night) + timed->after_start_s;
    if (timed->status != MONEY_RECEIPT_COMPLETE) fact.complete_utc = timed->after_start_s;
    (void)bench_put(&fact);
}

static void put_a_mixed_night(void) {
    sales_shared_bench_open();
    memset(listed, 0, sizeof listed);
    put_at(&(timed_receipt){40, NIGHT, MONEY_RECEIPT_COMPLETE, MONEY_RECEIPT_SALE, 30000});
    put_at(&(timed_receipt){12, NIGHT, MONEY_RECEIPT_COMPLETE, MONEY_RECEIPT_SALE, 7200});
    put_at(&(timed_receipt){77, NIGHT, MONEY_RECEIPT_OPEN, MONEY_RECEIPT_SALE, 0});
    put_at(&(timed_receipt){25, NIGHT, MONEY_RECEIPT_COMPLETE, MONEY_RECEIPT_REFUND, 30000});
    put_at(&(timed_receipt){31, NIGHT + 1, MONEY_RECEIPT_COMPLETE, MONEY_RECEIPT_SALE, 3600});
    put_at(&(timed_receipt){9, NIGHT, MONEY_RECEIPT_VOID, MONEY_RECEIPT_SALE, 0});
    put_at(&(timed_receipt){18, NIGHT, MONEY_RECEIPT_COMPLETE, MONEY_RECEIPT_SALE, 18000});
}

static void t_a_night_lists_its_complete_receipts_by_time_then_id(ctest_t *test) {
    put_a_mixed_night();
    CHECK_EQ_U64(test, money_sales_shared_night_receipts(bench_sales(), NIGHT, listed, LISTED), 4);
    CHECK_EQ_U64(test, listed[0]->receipt, 12);
    CHECK_EQ_U64(test, listed[1]->receipt, 18);
    CHECK_EQ_U64(test, listed[2]->receipt, 25);
    CHECK_EQ_U64(test, listed[3]->receipt, 40);
    CHECK_EQ_I64(test, listed[0]->complete_utc, sales_shared_bench_start(NIGHT) + 7200);
    CHECK_EQ_I64(test, listed[3]->complete_utc, sales_shared_bench_start(NIGHT) + 30000);
    CHECK_EQ_U64(test, listed[2]->kind, MONEY_RECEIPT_REFUND);
    CHECK_EQ_I64(test, listed[1]->card_cents, 3400);
    CHECK_EQ_I64(test, listed[1]->tip_cents, 150);
    CHECK(test, listed[1] == money_sales_shared_receipt(bench_sales(), 18));
}

static void t_two_receipts_of_one_time_list_by_id(ctest_t *test) {
    sales_shared_bench_open();
    put_at(&(timed_receipt){30, NIGHT, MONEY_RECEIPT_COMPLETE, MONEY_RECEIPT_SALE, 5000});
    put_at(&(timed_receipt){20, NIGHT, MONEY_RECEIPT_COMPLETE, MONEY_RECEIPT_SALE, 5000});
    CHECK_EQ_U64(test, money_sales_shared_night_receipts(bench_sales(), NIGHT, listed, LISTED), 2);
    CHECK_EQ_U64(test, listed[0]->receipt, 20);
    CHECK_EQ_U64(test, listed[1]->receipt, 30);
}

static void t_the_list_keeps_the_earliest_receipts_up_to_cap(ctest_t *test) {
    put_a_mixed_night();
    CHECK_EQ_U64(test, money_sales_shared_night_receipts(bench_sales(), NIGHT, listed, 2), 2);
    CHECK_EQ_U64(test, listed[0]->receipt, 12);
    CHECK_EQ_U64(test, listed[1]->receipt, 18);
    CHECK(test, listed[2] == NULL);
    CHECK_EQ_U64(test, money_sales_shared_night_receipts(bench_sales(), NIGHT, listed, 3), 3);
    CHECK_EQ_U64(test, listed[2]->receipt, 25);
    CHECK_EQ_U64(test, money_sales_shared_night_receipts(bench_sales(), NIGHT, listed, 1), 1);
    CHECK_EQ_U64(test, listed[0]->receipt, 12);
}

static void t_a_night_without_complete_receipts_lists_nothing(ctest_t *test) {
    sales_shared_bench_open();
    memset(listed, 0, sizeof listed);
    CHECK_EQ_U64(test, money_sales_shared_night_receipts(bench_sales(), NIGHT, listed, LISTED), 0);
    put_a_mixed_night();
    CHECK_EQ_U64(test, money_sales_shared_night_receipts(bench_sales(), NIGHT + 2, listed, LISTED), 0);
    CHECK_EQ_U64(test, money_sales_shared_night_receipts(bench_sales(), NIGHT - 1, listed, LISTED), 0);
    CHECK_EQ_U64(test, money_sales_shared_night_receipts(bench_sales(), NIGHT + 1, listed, LISTED), 1);
    CHECK_EQ_U64(test, listed[0]->receipt, 31);
    put_at(&(timed_receipt){31, NIGHT + 1, MONEY_RECEIPT_VOID, MONEY_RECEIPT_SALE, 0});
    CHECK_EQ_U64(test, money_sales_shared_night_receipts(bench_sales(), NIGHT + 1, listed, LISTED), 0);
}

static void t_bad_input_lists_nothing(ctest_t *test) {
    put_a_mixed_night();
    CHECK_EQ_U64(test, money_sales_shared_night_receipts(NULL, NIGHT, listed, LISTED), 0);
    CHECK_EQ_U64(test, money_sales_shared_night_receipts(bench_sales(), NIGHT, NULL, LISTED), 0);
    CHECK_EQ_U64(test, money_sales_shared_night_receipts(bench_sales(), NIGHT, listed, 0), 0);
    CHECK(test, listed[0] == NULL);
    CHECK_EQ_U64(test, money_sales_shared_night_receipts(bench_sales(), MONEY_NIGHT_MIN - 1, listed, LISTED), 0);
    CHECK_EQ_U64(test, money_sales_shared_night_receipts(bench_sales(), MONEY_NIGHT_MAX + 1, listed, LISTED), 0);
    CHECK_EQ_U64(test, money_sales_shared_night_receipts(bench_sales(), INT32_MIN, listed, LISTED), 0);
    CHECK_EQ_U64(test, money_sales_shared_night_receipts(bench_sales(), INT32_MAX, listed, LISTED), 0);
}

static void t_only_a_complete_receipt_keeps_its_time(ctest_t *test) {
    sales_shared_bench_open();
    put_at(&(timed_receipt){5, NIGHT, MONEY_RECEIPT_OPEN, MONEY_RECEIPT_SALE, sales_shared_bench_start(NIGHT) + 600});
    CHECK_EQ_I64(test, money_sales_shared_receipt(bench_sales(), 5)->complete_utc, 0);
    put_at(&(timed_receipt){5, NIGHT, MONEY_RECEIPT_COMPLETE, MONEY_RECEIPT_SALE, 4000});
    CHECK_EQ_I64(test, money_sales_shared_receipt(bench_sales(), 5)->complete_utc, sales_shared_bench_start(NIGHT) + 4000);
    put_at(&(timed_receipt){5, NIGHT, MONEY_RECEIPT_VOID, MONEY_RECEIPT_SALE, sales_shared_bench_start(NIGHT) + 600});
    CHECK_EQ_I64(test, money_sales_shared_receipt(bench_sales(), 5)->complete_utc, 0);
}

static void put_le(uint8_t *bytes, size_t place, uint64_t value, size_t width) {
    for (size_t shift = 0; shift < width; shift++) bytes[place + shift] = (uint8_t)(value >> (8u * shift));
}

static void encode_logged_receipt(uint8_t *fact, int64_t complete_utc) {
    memset(fact, 0, FACT_BYTES);
    put_le(fact, 0, 4242, 4);
    put_le(fact, 4, NIGHT, 4);
    put_le(fact, 8, (uint64_t)complete_utc, 8);
    put_le(fact, 16, 500, 4);
    put_le(fact, 20, 2600, 4);
    put_le(fact, 24, 100, 4);
    put_le(fact, 28, 300, 4);
    fact[32] = MONEY_REG_DOOR;
    fact[33] = MONEY_RECEIPT_COMPLETE;
    fact[34] = MONEY_RECEIPT_SALE;
}

static void t_a_logged_receipt_fact_replays_into_the_kept_record(ctest_t *test) {
    uint8_t fact[FACT_BYTES];
    const money_sales_shared_kept *kept;
    sales_shared_bench_open();
    encode_logged_receipt(fact, sales_shared_bench_start(NIGHT) + 12345);
    CHECK_EQ_I64(test, sales_shared_bench_fold(MONEY_SALES_RECEIPT_SET, fact, sizeof fact, true), EVTEST_OK);
    kept = money_sales_shared_receipt(bench_sales(), 4242);
    CHECK(test, kept != NULL);
    CHECK_EQ_I64(test, kept->night, NIGHT);
    CHECK_EQ_I64(test, kept->complete_utc, sales_shared_bench_start(NIGHT) + 12345);
    CHECK_EQ_I64(test, kept->cash_cents, 500);
    CHECK_EQ_I64(test, kept->card_cents, 2600);
    CHECK_EQ_I64(test, kept->other_cents, 100);
    CHECK_EQ_I64(test, kept->tip_cents, 300);
    CHECK_EQ_U64(test, kept->reg, MONEY_REG_DOOR);
    CHECK_EQ_I64(test, money_sales_shared_night_of(bench_sales(), NIGHT)->door_cents, 2900);
    memset(listed, 0, sizeof listed);
    CHECK_EQ_U64(test, money_sales_shared_night_receipts(bench_sales(), NIGHT, listed, LISTED), 1);
    CHECK(test, listed[0] == kept);
}

CTEST_SUITE("money_sales_shared_receipts",
    {"a_night_lists_its_complete_receipts_by_time_then_id", t_a_night_lists_its_complete_receipts_by_time_then_id},
    {"two_receipts_of_one_time_list_by_id", t_two_receipts_of_one_time_list_by_id},
    {"the_list_keeps_the_earliest_receipts_up_to_cap", t_the_list_keeps_the_earliest_receipts_up_to_cap},
    {"a_night_without_complete_receipts_lists_nothing", t_a_night_without_complete_receipts_lists_nothing},
    {"bad_input_lists_nothing", t_bad_input_lists_nothing},
    {"only_a_complete_receipt_keeps_its_time", t_only_a_complete_receipt_keeps_its_time},
    {"a_logged_receipt_fact_replays_into_the_kept_record", t_a_logged_receipt_fact_replays_into_the_kept_record})
