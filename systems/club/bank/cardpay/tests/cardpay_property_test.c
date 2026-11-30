#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/bank/cardpay/tests/cpfx.h"
#include "systems/club/bank/cardpay/tests/cpmodel.h"

enum {
    SALES = 600,
    VERSIONS_MAX = 4,
    COPIES_MAX = 3,
    DELIVERIES_CAP = SALES * VERSIONS_MAX * COPIES_MAX,
    FIRST_NIGHT = CPFX_NIGHT,
    NIGHTS = 9
};

static cardpay_sale_t g_deliveries[DELIVERIES_CAP];
static cardpay_sale_t g_final[SALES + 1];
static ev_t g_facts[DELIVERIES_CAP];
static cardpay_night_t g_expected[NIGHTS];
static bool g_touched[NIGHTS];
static cardpay_slice_t g_slice, g_replayed;
static uint64_t g_state;
static size_t g_n_deliveries, g_n_facts;

static uint32_t random_below(uint32_t bound) {
    return cpmodel_random_below(&g_state, bound);
}

static void add_copies(const cardpay_sale_t *version) {
    uint32_t copies = 1u + random_below(COPIES_MAX), copy;
    for (copy = 0; copy < copies; copy++) g_deliveries[g_n_deliveries++] = *version;
}

static void invent_deliveries(void) {
    uint32_t number, version;
    g_n_deliveries = 0;
    for (number = 1; number <= SALES; number++) {
        uint32_t versions = 1u + random_below(VERSIONS_MAX);
        for (version = 0; version < versions; version++) {
            cardpay_sale_t invented = cpmodel_invent(&g_state, number, FIRST_NIGHT + (int32_t)random_below(NIGHTS));
            add_copies(&invented);
        }
    }
}

static void shuffle_deliveries(void) {
    size_t position;
    for (position = g_n_deliveries - 1u; position > 0; position--) {
        size_t other = random_below((uint32_t)(position + 1u));
        cardpay_sale_t held = g_deliveries[position];
        g_deliveries[position] = g_deliveries[other];
        g_deliveries[other] = held;
    }
}

static void deliver_one(const cardpay_sale_t *sale) {
    ev_t command = cpfx_ev(CARDPAY_PUT_SALE, sale, sizeof *sale);
    g_n_facts += cpfx_deliver(&g_slice, &command, &g_facts[g_n_facts]);
}

static uint32_t number_of(const cardpay_sale_t *sale) {
    return (uint32_t)sale->sale_id[0] | (uint32_t)sale->sale_id[1] << 8 | (uint32_t)sale->sale_id[2] << 16;
}

static void deliver_all(void) {
    size_t position;
    memset(&g_slice, 0, sizeof g_slice);
    memset(g_touched, 0, sizeof g_touched);
    memset(g_final, 0, sizeof g_final);
    g_n_facts = 0;
    for (position = 0; position < g_n_deliveries; position++) {
        deliver_one(&g_deliveries[position]);
        g_final[number_of(&g_deliveries[position])] = g_deliveries[position];
        g_touched[g_deliveries[position].night - FIRST_NIGHT] = true;
    }
}

static void expect_from_final_states(void) {
    uint32_t number;
    int32_t position;
    memset(g_expected, 0, sizeof g_expected);
    for (position = 0; position < NIGHTS; position++) g_expected[position].night = FIRST_NIGHT + position;
    for (number = 1; number <= SALES; number++) {
        cpmodel_expect(&g_expected[g_final[number].night - FIRST_NIGHT], &g_final[number]);
    }
}

static void run_seed(uint64_t seed) {
    g_state = seed;
    invent_deliveries();
    shuffle_deliveries();
    deliver_all();
    expect_from_final_states();
}

static unsigned nights_matching_their_final_sales(void) {
    unsigned matching = 0;
    int32_t position;
    for (position = 0; position < NIGHTS; position++) {
        const cardpay_night_t *record = cardpay_night(&g_slice, FIRST_NIGHT + position);
        if (!g_touched[position] && record == NULL) matching++;
        if (record != NULL && memcmp(record, &g_expected[position], sizeof *record) == 0) matching++;
    }
    return matching;
}

static unsigned sales_kept_in_their_final_state(void) {
    unsigned matching = 0;
    uint32_t number;
    for (number = 1; number <= SALES; number++) {
        const cardpay_sale_t *kept = cardpay_sale(&g_slice, g_final[number].sale_id);
        if (kept != NULL && memcmp(kept, &g_final[number], sizeof *kept) == 0) matching++;
    }
    return matching;
}

static void check_seed(ctest_t *test, uint64_t seed) {
    run_seed(seed);
    CHECK(test, g_n_deliveries > SALES * 2u);
    CHECK_EQ_U64(test, nights_matching_their_final_sales(), NIGHTS);
    CHECK_EQ_U64(test, sales_kept_in_their_final_state(), SALES);
    CHECK_EQ_U64(test, g_slice.n_kept, SALES);
    CHECK_EQ_U64(test, g_slice.n_rejected, 0);
}

static void t_shuffled_deliveries_leave_nights_equal_to_final_sales(ctest_t *test) {
    check_seed(test, 1);
}

static void t_another_seed_leaves_nights_equal_to_final_sales(ctest_t *test) {
    check_seed(test, 20261130);
}

static size_t deliver_final_states_again(void) {
    size_t before = g_n_facts;
    uint32_t number;
    for (number = 1; number <= SALES; number++) deliver_one(&g_final[number]);
    return g_n_facts - before;
}

static void t_delivering_the_final_states_again_emits_nothing(ctest_t *test) {
    run_seed(7);
    CHECK_EQ_U64(test, deliver_final_states_again(), 0);
    CHECK_EQ_U64(test, nights_matching_their_final_sales(), NIGHTS);
}

static void t_replaying_the_facts_rebuilds_the_same_bytes(ctest_t *test) {
    size_t position;
    run_seed(11);
    memset(&g_replayed, 0, sizeof g_replayed);
    for (position = 0; position < g_n_facts; position++) cardpay_fold(&g_replayed, &g_facts[position]);
    CHECK(test, g_n_facts > SALES);
    CHECK_EQ_MEM(test, &g_replayed, sizeof g_replayed, &g_slice, sizeof g_slice);
}

CTEST_SUITE("cardpay_property",
    {"shuffled_deliveries_leave_nights_equal_to_final_sales", t_shuffled_deliveries_leave_nights_equal_to_final_sales},
    {"another_seed_leaves_nights_equal_to_final_sales", t_another_seed_leaves_nights_equal_to_final_sales},
    {"delivering_the_final_states_again_emits_nothing", t_delivering_the_final_states_again_emits_nothing},
    {"replaying_the_facts_rebuilds_the_same_bytes", t_replaying_the_facts_rebuilds_the_same_bytes})
