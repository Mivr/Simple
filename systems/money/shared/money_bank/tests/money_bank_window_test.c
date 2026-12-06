#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_bank/tests/money_bank_invent.h"

enum {
    SALES = MONEY_BANK_KEPT_CAP + 600,
    FIRST_NIGHT = MONEY_BANK_BENCH_NIGHT,
    NIGHTS = 30,
    CORRECTIONS_IN_TEN = 3,
    FACTS_CAP = SALES * 2,
    FACT_BYTES = 48
};

typedef struct logged_fact {
    uint16_t kind;
    unsigned char bytes[FACT_BYTES];
} logged_fact;

static bank_cardpay_sale accepted[SALES + 1];
static uint32_t refused[NIGHTS];
static money_bank_night expected[NIGHTS];
static logged_fact facts[FACTS_CAP];
static money_bank_bank replayed;
static uint64_t seed_state;
static size_t fact_count;
static unsigned refusal_count;
static unsigned wrong_refusals;

static int32_t first_night_of(uint32_t number) {
    return FIRST_NIGHT + (int32_t)((number - 1u) * NIGHTS / SALES);
}

static void log_fact(uint16_t kind, const void *payload, size_t bytes) {
    facts[fact_count].kind = kind;
    memcpy(facts[fact_count].bytes, payload, bytes);
    fact_count++;
    (void)money_bank_bench_direct_fold(kind, payload, (uint32_t)bytes);
}

static void refuse_too_old(const bank_cardpay_sale *sale, bool was_kept) {
    bank_cardpay_rejected rejected = {.night = sale->night, .command = BANK_CARDPAY_COMMAND_PUT_SALE,
                                      .reason = BANK_CARDPAY_REJECT_TOO_OLD};
    memcpy(rejected.sale, sale->sale_id, sizeof rejected.sale);
    if (was_kept) wrong_refusals++;
    log_fact(BANK_CARDPAY_REJECTED, &rejected, sizeof rejected);
    refused[sale->night - FIRST_NIGHT]++;
    refusal_count++;
}

static void deliver(const bank_cardpay_sale *sale) {
    const money_bank_bank *state = money_bank_bench_direct();
    bool was_kept = money_bank_sale_of(state, sale->sale_id) != NULL;
    if (!was_kept && sale->night <= money_bank_frozen_up_to(state)) {
        refuse_too_old(sale, was_kept);
        return;
    }
    log_fact(BANK_CARDPAY_SALE_SET, sale, sizeof *sale);
    accepted[money_bank_invent_number_of(sale)] = *sale;
}

static void correct_an_earlier_sale(uint32_t newest) {
    uint32_t target = newest - money_bank_invent_below(&seed_state, newest);
    int32_t night = accepted[target].night != 0 ? accepted[target].night : first_night_of(target);
    bank_cardpay_sale correction = money_bank_invent_sale(&seed_state, target, night);
    deliver(&correction);
}

static void run_seed(uint64_t seed) {
    money_bank_bench_direct_reset();
    memset(accepted, 0, sizeof accepted);
    memset(refused, 0, sizeof refused);
    seed_state = seed;
    fact_count = 0;
    refusal_count = 0;
    wrong_refusals = 0;
    for (uint32_t number = 1; number <= SALES; number++) {
        bank_cardpay_sale first = money_bank_invent_sale(&seed_state, number, first_night_of(number));
        deliver(&first);
        if (money_bank_invent_below(&seed_state, 10) < CORRECTIONS_IN_TEN) correct_an_earlier_sale(number);
    }
}

static unsigned nights_matching_the_accepted_sales(void) {
    unsigned matching = 0;
    memset(expected, 0, sizeof expected);
    for (int32_t position = 0; position < NIGHTS; position++) {
        expected[position].night = FIRST_NIGHT + position;
        expected[position].refused = refused[position];
    }
    for (uint32_t number = 1; number <= SALES; number++) {
        money_bank_invent_expect(&expected[accepted[number].night - FIRST_NIGHT], &accepted[number]);
    }
    for (int32_t position = 0; position < NIGHTS; position++) {
        const money_bank_night *record = money_bank_night_of(money_bank_bench_direct(), FIRST_NIGHT + position);
        if (record != NULL && memcmp(record, &expected[position], sizeof *record) == 0) matching++;
    }
    return matching;
}

static void t_totals_stay_exact_and_corrections_of_evicted_sales_are_refused(ctest_t *test) {
    const money_bank_bank *state = money_bank_bench_direct();
    run_seed(3);
    CHECK(test, refusal_count > 0);
    CHECK_EQ_U64(test, wrong_refusals, 0);
    CHECK_EQ_U64(test, state->n_rejected, refusal_count);
    CHECK_EQ_U64(test, state->n_kept, MONEY_BANK_KEPT_CAP);
    CHECK(test, money_bank_frozen_up_to(state) >= FIRST_NIGHT);
    CHECK(test, money_bank_frozen_up_to(state) < FIRST_NIGHT + NIGHTS - 1);
    CHECK_EQ_U64(test, nights_matching_the_accepted_sales(), NIGHTS);
}

static void t_replaying_evictions_and_refusals_rebuilds_the_same_bytes(ctest_t *test) {
    run_seed(5);
    replayed = *money_bank_bench_direct();
    money_bank_bench_direct_reset();
    for (size_t position = 0; position < fact_count; position++) {
        (void)money_bank_bench_direct_fold(facts[position].kind, facts[position].bytes, FACT_BYTES);
    }
    CHECK(test, refusal_count > 0);
    CHECK_EQ_MEM(test, &replayed, sizeof replayed, money_bank_bench_direct(), sizeof replayed);
}

CTEST_SUITE("money_bank_window",
    {"totals_stay_exact_and_corrections_of_evicted_sales_are_refused",
     t_totals_stay_exact_and_corrections_of_evicted_sales_are_refused},
    {"replaying_evictions_and_refusals_rebuilds_the_same_bytes",
     t_replaying_evictions_and_refusals_rebuilds_the_same_bytes})
