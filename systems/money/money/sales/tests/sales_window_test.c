#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/sales/tests/sales_bench.h"
#include "systems/money/money/sales/tests/sales_direct.h"
#include "systems/money/money/sales/tests/sales_model.h"

enum { RECEIPTS = MONEY_SALES_SHARED_KEPT_CAP + 1600, FIRST_NIGHT = 20790, NIGHTS = 9, CORRECTION_IN_TEN = 6 };

static money_sales_receipt accepted[RECEIPTS + 1];
static uint32_t refused_of[NIGHTS];
static money_sales_shared_night expected[NIGHTS];
static money_sales_shared_sales part;
static direct_sink sink;
static uint64_t random_state;
static unsigned refused_count;
static unsigned wrong_refusals;

static int32_t first_night_of(uint32_t receipt) {
    return FIRST_NIGHT + (int32_t)((receipt - 1u) * NIGHTS / RECEIPTS);
}

static uint8_t refusal_reason(void) {
    if (sink.commits != 1 || sink.kinds[0] != MONEY_SALES_REJECTED) return 0;
    return sink.bytes[0][offsetof(money_sales_rejected, reason)];
}

static void deliver(const money_sales_receipt *receipt) {
    bool was_kept = money_sales_shared_receipt(&part, receipt->receipt) != NULL;
    money_sales_receipt kept = *receipt;
    uint8_t reason;
    direct_put(&part, receipt, &sink);
    direct_fold_outputs(&part, &sink);
    reason = refusal_reason();
    if (reason != 0) {
        if (was_kept || reason != MONEY_SALES_SHARED_REJECT_TOO_OLD) wrong_refusals++;
        refused_of[receipt->night - FIRST_NIGHT]++;
        refused_count++;
        return;
    }
    smodel_normalise(&kept);
    accepted[kept.receipt] = kept;
}

static void correct_an_earlier_receipt(uint32_t newest) {
    uint32_t target = newest - smodel_random_below(&random_state, newest);
    int32_t night = accepted[target].receipt != 0 ? accepted[target].night : first_night_of(target);
    money_sales_receipt correction = smodel_invent(&random_state, target, night);
    deliver(&correction);
}

static void run_seed(uint64_t seed) {
    memset(&part, 0, sizeof part);
    memset(accepted, 0, sizeof accepted);
    memset(refused_of, 0, sizeof refused_of);
    random_state = seed;
    refused_count = 0;
    wrong_refusals = 0;
    for (uint32_t receipt = 1; receipt <= RECEIPTS; receipt++) {
        money_sales_receipt first = smodel_invent(&random_state, receipt, first_night_of(receipt));
        deliver(&first);
        if (smodel_random_below(&random_state, 10) < CORRECTION_IN_TEN) correct_an_earlier_receipt(receipt);
    }
}

static void expect_from_accepted_states(void) {
    memset(expected, 0, sizeof expected);
    for (int32_t index = 0; index < NIGHTS; index++) {
        expected[index].night = FIRST_NIGHT + index;
        expected[index].source = MONEY_SOURCE_RECEIPTS;
        expected[index].refused = refused_of[index];
    }
    for (uint32_t receipt = 1; receipt <= RECEIPTS; receipt++) {
        const money_sales_receipt *last = &accepted[receipt];
        if (last->receipt != 0) smodel_expect(&expected[last->night - FIRST_NIGHT], last);
    }
}

static unsigned nights_matching_accepted_receipts(void) {
    unsigned matching = 0;
    expect_from_accepted_states();
    for (int32_t index = 0; index < NIGHTS; index++) {
        const money_sales_shared_night *record = money_sales_shared_night_of(&part, FIRST_NIGHT + index);
        if (record != NULL && memcmp(record, &expected[index], sizeof *record) == 0 && bench_income_balances(record)) {
            matching++;
        }
    }
    return matching;
}

static unsigned kept_receipts_in_their_accepted_state(void) {
    unsigned matching = 0;
    for (uint32_t receipt = 1; receipt <= RECEIPTS; receipt++) {
        const money_sales_shared_kept *kept = money_sales_shared_receipt(&part, receipt);
        if (kept != NULL && smodel_kept_is(kept, &accepted[receipt])) matching++;
    }
    return matching;
}

static void check_seed(ctest_t *test, uint64_t seed) {
    run_seed(seed);
    CHECK(test, refused_count > 0);
    CHECK_EQ_U64(test, wrong_refusals, 0);
    CHECK_EQ_U64(test, part.n_rejected, refused_count);
    CHECK_EQ_U64(test, nights_matching_accepted_receipts(), NIGHTS);
    CHECK_EQ_U64(test, kept_receipts_in_their_accepted_state(), MONEY_SALES_SHARED_KEPT_CAP);
    CHECK(test, money_sales_shared_frozen_up_to(&part) >= FIRST_NIGHT);
    CHECK(test, money_sales_shared_frozen_up_to(&part) < first_night_of(RECEIPTS));
}

static void t_corrections_past_the_window_are_refused_and_totals_stay_exact(ctest_t *test) {
    check_seed(test, 3);
    check_seed(test, 424242);
}

CTEST_SUITE("sales_window",
            {"corrections_past_the_window_are_refused_and_totals_stay_exact",
             t_corrections_past_the_window_are_refused_and_totals_stay_exact})
