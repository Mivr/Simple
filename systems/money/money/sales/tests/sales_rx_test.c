#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/sales/tests/sales_bench.h"

static money_sales_shared_sales live;
static uint32_t fact_count;

static void count_facts(void) {
    fact_count += sales_bench_count() - sales_bench_count_of(MONEY_SALES_NIGHT_FIGURES);
}

static uint16_t put_first_kind(const money_sales_receipt *receipt) {
    if (sales_bench_put(receipt) != EVTEST_OK) return EV_NO_KIND;
    count_facts();
    return sales_bench_kind(0);
}

static bool put_a_night_of_receipts(void) {
    money_sales_receipt sale = bench_sale(101, BENCH_NIGHT);
    money_sales_receipt door = bench_sale(102, BENCH_NIGHT);
    money_sales_receipt open = bench_in_state(103, MONEY_RECEIPT_OPEN);
    bench_cents cash = {2000, 0, 0, 0};
    bool held = true;
    door.reg = MONEY_REG_DOOR;
    sales_bench_amounts(&door, &cash);
    held = held && put_first_kind(&sale) == MONEY_SALES_RECEIPT_SET;
    held = held && put_first_kind(&door) == MONEY_SALES_RECEIPT_SET;
    held = held && put_first_kind(&open) == MONEY_SALES_RECEIPT_SET;
    sale.status = MONEY_RECEIPT_VOID;
    held = held && put_first_kind(&sale) == MONEY_SALES_RECEIPT_SET;
    held = held && sales_bench_mark(bench_start(BENCH_NIGHT + 1)) == EVTEST_OK && sales_bench_kind(0) == MONEY_SALES_TAKEN_UP_TO;
    count_facts();
    return held;
}

static void t_a_receipt_sequence_through_rx_gives_the_expected_night(ctest_t *test) {
    const money_sales_shared_night *night;
    CHECK(test, sales_bench_open());
    fact_count = 0;
    CHECK(test, put_a_night_of_receipts());
    CHECK_EQ_U64(test, fact_count, 5);
    CHECK(test, bench_figures_follow(1, BENCH_NIGHT));
    night = money_sales_shared_night_of(bench_part(), BENCH_NIGHT);
    CHECK(test, night != NULL);
    CHECK_EQ_U64(test, night->receipts, 1);
    CHECK_EQ_U64(test, night->voided, 1);
    CHECK_EQ_U64(test, night->open, 1);
    CHECK_EQ_I64(test, night->door_cents, 2000);
    CHECK_EQ_I64(test, night->bar_cents, 0);
    CHECK(test, money_sales_shared_night_final(bench_part(), BENCH_NIGHT));
}

static uint64_t seq_at(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    return evtest_output(&sales_bench_kit()->bench, index, &head, &payload) ? head.seq : 0;
}

static void t_totals_then_receipt_are_two_logged_effects_in_order(ctest_t *test) {
    money_sales_receipt sale = bench_sale(101, BENCH_NIGHT);
    CHECK(test, sales_bench_open());
    CHECK_EQ_I64(test, bench_store_totals(BENCH_NIGHT, 50000, 20000), EVTEST_OK);
    CHECK_EQ_I64(test, sales_bench_put(&sale), EVTEST_OK);
    CHECK_EQ_U64(test, sales_bench_count(), 3);
    CHECK_EQ_U64(test, sales_bench_kind(0), MONEY_SALES_NIGHT_TOTALS_DROPPED);
    CHECK_EQ_U64(test, sales_bench_kind(1), MONEY_SALES_RECEIPT_SET);
    CHECK_EQ_U64(test, sales_bench_kind(2), MONEY_SALES_NIGHT_FIGURES);
    CHECK_EQ_U64(test, seq_at(1), seq_at(0) + 1u);
    CHECK_EQ_U64(test, seq_at(2), seq_at(1) + 1u);
    CHECK_EQ_U64(test, money_sales_shared_night_of(bench_part(), BENCH_NIGHT)->totals_dropped, 1);
}

static void t_an_identical_delivery_appends_nothing(ctest_t *test) {
    money_sales_receipt sale = bench_sale(101, BENCH_NIGHT);
    uint64_t next;
    CHECK(test, sales_bench_open());
    CHECK_EQ_U64(test, put_first_kind(&sale), MONEY_SALES_RECEIPT_SET);
    next = evtest_next_seq(&sales_bench_kit()->bench);
    CHECK_EQ_I64(test, sales_bench_put(&sale), EVTEST_OK);
    CHECK_EQ_U64(test, sales_bench_count(), 0);
    CHECK_EQ_U64(test, evtest_next_seq(&sales_bench_kit()->bench), next + 1u);
}

static void t_a_refusal_is_a_logged_effect(ctest_t *test) {
    money_sales_receipt sale = bench_sale(0, BENCH_NIGHT);
    CHECK(test, sales_bench_open());
    CHECK_EQ_I64(test, sales_bench_put(&sale), EVTEST_OK);
    CHECK(test, bench_refused_with(MONEY_SALES_REJECT_BAD_FIELD));
    CHECK_EQ_U64(test, bench_part()->n_rejected, 1);
}

static void t_replaying_the_log_rebuilds_the_same_slice(ctest_t *test) {
    money_sales_receipt bad = bench_sale(0, BENCH_NIGHT);
    money_sales_receipt moved = bench_sale(101, BENCH_NIGHT + 1);
    CHECK(test, sales_bench_open());
    fact_count = 0;
    CHECK_EQ_I64(test, bench_store_totals(BENCH_NIGHT + 1, 50000, 20000), EVTEST_OK);
    CHECK(test, put_a_night_of_receipts());
    CHECK_EQ_U64(test, put_first_kind(&bad), MONEY_SALES_REJECTED);
    CHECK_EQ_U64(test, put_first_kind(&moved), MONEY_SALES_NIGHT_TOTALS_DROPPED);
    CHECK_EQ_U64(test, fact_count, 8);
    memcpy(&live, bench_part(), sizeof live);
    CHECK_EQ_I64(test, evtest_kit_refold(sales_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, bench_part(), sizeof live, &live, sizeof live);
}

static bool put_sales_at(const int64_t *after_start_s, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        money_sales_receipt sale = bench_sale(201u + index, BENCH_NIGHT);
        sale.complete_utc = bench_start(BENCH_NIGHT) + after_start_s[index];
        if (put_first_kind(&sale) != MONEY_SALES_RECEIPT_SET) return false;
    }
    return true;
}

static void t_replay_rebuilds_receipt_times_and_the_night_listing(ctest_t *test) {
    static const int64_t after_start_s[] = {20000, 5000, 20000, 9000};
    const money_sales_shared_kept *listed[8] = {0};
    CHECK(test, sales_bench_open());
    CHECK(test, put_sales_at(after_start_s, 4));
    memcpy(&live, bench_part(), sizeof live);
    CHECK_EQ_I64(test, evtest_kit_refold(sales_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, bench_part(), sizeof live, &live, sizeof live);
    CHECK_EQ_U64(test, money_sales_shared_night_receipts(bench_part(), BENCH_NIGHT, listed, 8), 4);
    CHECK_EQ_U64(test, listed[0]->receipt, 202);
    CHECK_EQ_U64(test, listed[1]->receipt, 204);
    CHECK_EQ_U64(test, listed[2]->receipt, 201);
    CHECK_EQ_U64(test, listed[3]->receipt, 203);
    CHECK_EQ_I64(test, listed[3]->complete_utc, bench_start(BENCH_NIGHT) + 20000);
}

CTEST_SUITE("sales_rx",
            {"a_receipt_sequence_through_rx_gives_the_expected_night",
             t_a_receipt_sequence_through_rx_gives_the_expected_night},
            {"totals_then_receipt_are_two_logged_effects_in_order", t_totals_then_receipt_are_two_logged_effects_in_order},
            {"an_identical_delivery_appends_nothing", t_an_identical_delivery_appends_nothing},
            {"a_refusal_is_a_logged_effect", t_a_refusal_is_a_logged_effect},
            {"replaying_the_log_rebuilds_the_same_slice", t_replaying_the_log_rebuilds_the_same_slice},
            {"replay_rebuilds_receipt_times_and_the_night_listing", t_replay_rebuilds_receipt_times_and_the_night_listing})
