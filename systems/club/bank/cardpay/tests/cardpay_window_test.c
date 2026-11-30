#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/bank/cardpay/tests/cpfx.h"
#include "systems/club/bank/cardpay/tests/cpmodel.h"

enum {
    SALES = CARDPAY_KEPT_CAP + 600,
    FIRST_NIGHT = CPFX_NIGHT,
    NIGHTS = 30,
    CORRECTIONS_IN_TEN = 3,
    DELIVERIES_CAP = SALES * 2
};

static cardpay_sale_t g_accepted[SALES + 1];
static uint32_t g_refused[NIGHTS];
static cardpay_night_t g_expected[NIGHTS];
static ev_t g_facts[DELIVERIES_CAP];
static cardpay_slice_t g_slice, g_replayed;
static uint64_t g_state;
static size_t g_n_facts;
static unsigned g_n_refused, g_wrong_refusals;

static int32_t first_night_of(uint32_t number) {
    return FIRST_NIGHT + (int32_t)((number - 1u) * NIGHTS / SALES);
}

static uint32_t number_of(const cardpay_sale_t *sale) {
    return (uint32_t)sale->sale_id[0] | (uint32_t)sale->sale_id[1] << 8 | (uint32_t)sale->sale_id[2] << 16;
}

static void deliver(const cardpay_sale_t *sale) {
    bool was_kept = cardpay_sale(&g_slice, sale->sale_id) != NULL;
    ev_t command = cpfx_ev(CARDPAY_PUT_SALE, sale, sizeof *sale);
    unsigned emitted = cpfx_deliver(&g_slice, &command, &g_facts[g_n_facts]);
    const ev_t *fact = &g_facts[g_n_facts];
    g_n_facts += emitted;
    if (emitted == 1 && fact->h.type == CARDPAY_REJECTED) {
        if (was_kept || cpfx_rejected(fact).reason != CARDPAY_REJECT_TOO_OLD) g_wrong_refusals++;
        g_refused[sale->night - FIRST_NIGHT]++;
        g_n_refused++;
        return;
    }
    g_accepted[number_of(sale)] = *sale;
}

static void correct_an_earlier_sale(uint32_t newest) {
    uint32_t target = newest - cpmodel_random_below(&g_state, newest);
    int32_t night = g_accepted[target].night != 0 ? g_accepted[target].night : first_night_of(target);
    cardpay_sale_t correction = cpmodel_invent(&g_state, target, night);
    deliver(&correction);
}

static void run_seed(uint64_t seed) {
    uint32_t number;
    memset(&g_slice, 0, sizeof g_slice);
    memset(g_accepted, 0, sizeof g_accepted);
    memset(g_refused, 0, sizeof g_refused);
    g_state = seed;
    g_n_facts = 0;
    g_n_refused = 0;
    g_wrong_refusals = 0;
    for (number = 1; number <= SALES; number++) {
        cardpay_sale_t first = cpmodel_invent(&g_state, number, first_night_of(number));
        deliver(&first);
        if (cpmodel_random_below(&g_state, 10) < CORRECTIONS_IN_TEN) correct_an_earlier_sale(number);
    }
}

static unsigned nights_matching_the_accepted_sales(void) {
    unsigned matching = 0;
    uint32_t number;
    int32_t position;
    memset(g_expected, 0, sizeof g_expected);
    for (position = 0; position < NIGHTS; position++) {
        g_expected[position].night = FIRST_NIGHT + position;
        g_expected[position].refused = g_refused[position];
    }
    for (number = 1; number <= SALES; number++) {
        cpmodel_expect(&g_expected[g_accepted[number].night - FIRST_NIGHT], &g_accepted[number]);
    }
    for (position = 0; position < NIGHTS; position++) {
        const cardpay_night_t *record = cardpay_night(&g_slice, FIRST_NIGHT + position);
        if (record != NULL && memcmp(record, &g_expected[position], sizeof *record) == 0) matching++;
    }
    return matching;
}

static void t_totals_stay_exact_and_corrections_of_evicted_sales_are_refused(ctest_t *test) {
    run_seed(3);
    CHECK(test, g_n_refused > 0);
    CHECK_EQ_U64(test, g_wrong_refusals, 0);
    CHECK_EQ_U64(test, g_slice.n_rejected, g_n_refused);
    CHECK_EQ_U64(test, g_slice.n_kept, CARDPAY_KEPT_CAP);
    CHECK(test, cardpay_frozen_up_to(&g_slice) >= FIRST_NIGHT);
    CHECK(test, cardpay_frozen_up_to(&g_slice) < FIRST_NIGHT + NIGHTS - 1);
    CHECK_EQ_U64(test, nights_matching_the_accepted_sales(), NIGHTS);
}

static void t_replaying_evictions_and_refusals_rebuilds_the_same_bytes(ctest_t *test) {
    size_t position;
    run_seed(5);
    memset(&g_replayed, 0, sizeof g_replayed);
    for (position = 0; position < g_n_facts; position++) cardpay_fold(&g_replayed, &g_facts[position]);
    CHECK(test, g_n_refused > 0);
    CHECK_EQ_MEM(test, &g_replayed, sizeof g_replayed, &g_slice, sizeof g_slice);
}

CTEST_SUITE("cardpay_window",
    {"totals_stay_exact_and_corrections_of_evicted_sales_are_refused",
     t_totals_stay_exact_and_corrections_of_evicted_sales_are_refused},
    {"replaying_evictions_and_refusals_rebuilds_the_same_bytes",
     t_replaying_evictions_and_refusals_rebuilds_the_same_bytes})
