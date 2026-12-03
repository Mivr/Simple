#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_bank/tests/money_bank_invent.h"

enum {
    SALES = 150,
    VERSIONS_MAX = 4,
    COPIES_MAX = 3,
    DELIVERIES_CAP = SALES * VERSIONS_MAX * COPIES_MAX,
    FIRST_NIGHT = MONEY_BANK_BENCH_NIGHT,
    NIGHTS = 9
};

static bank_cardpay_sale deliveries[DELIVERIES_CAP];
static bank_cardpay_sale final_state[SALES + 1];
static money_bank_night expected[NIGHTS];
static bool touched[NIGHTS];
static money_bank_bank replayed;
static uint64_t seed_state;
static size_t delivery_count;

static uint32_t random_below(uint32_t bound) {
    return money_bank_invent_below(&seed_state, bound);
}

static void invent_deliveries(void) {
    delivery_count = 0;
    for (uint32_t number = 1; number <= SALES; number++) {
        uint32_t versions = 1u + random_below(VERSIONS_MAX);
        for (uint32_t version = 0; version < versions; version++) {
            bank_cardpay_sale invented = money_bank_invent_sale(&seed_state, number, FIRST_NIGHT + (int32_t)random_below(NIGHTS));
            uint32_t copies = 1u + random_below(COPIES_MAX);
            for (uint32_t copy = 0; copy < copies; copy++) deliveries[delivery_count++] = invented;
        }
    }
}

static void shuffle_deliveries(void) {
    for (size_t position = delivery_count - 1u; position > 0; position--) {
        size_t other = random_below((uint32_t)(position + 1u));
        bank_cardpay_sale held = deliveries[position];
        deliveries[position] = deliveries[other];
        deliveries[other] = held;
    }
}

static void deliver_all(void) {
    money_bank_bench_direct_reset();
    memset(touched, 0, sizeof touched);
    memset(final_state, 0, sizeof final_state);
    for (size_t position = 0; position < delivery_count; position++) {
        (void)money_bank_bench_direct_sale(&deliveries[position]);
        final_state[money_bank_invent_number_of(&deliveries[position])] = deliveries[position];
        touched[deliveries[position].night - FIRST_NIGHT] = true;
    }
}

static void expect_from_final_states(void) {
    memset(expected, 0, sizeof expected);
    for (int32_t position = 0; position < NIGHTS; position++) expected[position].night = FIRST_NIGHT + position;
    for (uint32_t number = 1; number <= SALES; number++) {
        money_bank_invent_expect(&expected[final_state[number].night - FIRST_NIGHT], &final_state[number]);
    }
}

static void run_seed(uint64_t seed) {
    seed_state = seed;
    invent_deliveries();
    shuffle_deliveries();
    deliver_all();
    expect_from_final_states();
}

static unsigned nights_matching_their_final_sales(void) {
    unsigned matching = 0;
    for (int32_t position = 0; position < NIGHTS; position++) {
        const money_bank_night *record = money_bank_night_of(money_bank_bench_direct(), FIRST_NIGHT + position);
        if (!touched[position] && record == NULL) matching++;
        if (record != NULL && memcmp(record, &expected[position], sizeof *record) == 0) matching++;
    }
    return matching;
}

static unsigned sales_kept_in_their_final_state(void) {
    unsigned matching = 0;
    for (uint32_t number = 1; number <= SALES; number++) {
        const bank_cardpay_sale *kept = money_bank_sale_of(money_bank_bench_direct(), final_state[number].sale_id);
        if (kept != NULL && memcmp(kept, &final_state[number], sizeof *kept) == 0) matching++;
    }
    return matching;
}

static void check_seed(ctest_t *test, uint64_t seed) {
    run_seed(seed);
    CHECK(test, delivery_count > SALES * 2u);
    CHECK_EQ_U64(test, nights_matching_their_final_sales(), NIGHTS);
    CHECK_EQ_U64(test, sales_kept_in_their_final_state(), SALES);
    CHECK_EQ_U64(test, money_bank_bench_direct()->n_kept, SALES);
    CHECK_EQ_U64(test, money_bank_bench_direct()->n_rejected, 0);
}

static void t_shuffled_deliveries_leave_nights_equal_to_final_sales(ctest_t *test) {
    check_seed(test, 1);
}

static void t_another_seed_leaves_nights_equal_to_final_sales(ctest_t *test) {
    check_seed(test, 20261130);
}

static void t_delivering_the_final_states_again_changes_nothing(ctest_t *test) {
    run_seed(7);
    for (uint32_t number = 1; number <= SALES; number++) (void)money_bank_bench_direct_sale(&final_state[number]);
    CHECK_EQ_U64(test, nights_matching_their_final_sales(), NIGHTS);
    CHECK_EQ_U64(test, sales_kept_in_their_final_state(), SALES);
}

static void t_replaying_the_facts_rebuilds_the_same_bytes(ctest_t *test) {
    run_seed(11);
    replayed = *money_bank_bench_direct();
    money_bank_bench_direct_reset();
    for (size_t position = 0; position < delivery_count; position++) (void)money_bank_bench_direct_sale(&deliveries[position]);
    CHECK_EQ_MEM(test, &replayed, sizeof replayed, money_bank_bench_direct(), sizeof replayed);
}

CTEST_SUITE("money_bank_property",
    {"shuffled_deliveries_leave_nights_equal_to_final_sales", t_shuffled_deliveries_leave_nights_equal_to_final_sales},
    {"another_seed_leaves_nights_equal_to_final_sales", t_another_seed_leaves_nights_equal_to_final_sales},
    {"delivering_the_final_states_again_changes_nothing", t_delivering_the_final_states_again_changes_nothing},
    {"replaying_the_facts_rebuilds_the_same_bytes", t_replaying_the_facts_rebuilds_the_same_bytes})
