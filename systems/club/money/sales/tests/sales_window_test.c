#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/sales/sales.h"

unsigned sfx_put_receipt(sales_slice_t *slice, const sales_receipt_t *receipt, ev_t *out);
sales_rejected_t sfx_rejected(const ev_t *event);
bool sfx_income_balances(const sales_night_t *night);
uint32_t smodel_random_below(uint64_t *state, uint32_t bound);
sales_receipt_t smodel_invent(uint64_t *state, uint32_t id, int32_t night);
void smodel_normalise(sales_receipt_t *receipt);
void smodel_expect(sales_night_t *night, const sales_receipt_t *receipt);
bool smodel_kept_is(const sales_kept_t *kept, const sales_receipt_t *receipt);

enum { RECEIPTS = SALES_KEPT_CAP + 1600, FIRST_NIGHT = 20790, NIGHTS = 9, CORRECTION_IN_TEN = 6 };

static sales_receipt_t g_accepted[RECEIPTS + 1];
static uint32_t g_refused[NIGHTS];
static sales_night_t g_expected[NIGHTS];
static sales_slice_t g_s;
static ev_t g_out[2];
static uint64_t g_state;
static unsigned g_n_refused, g_wrong_refusals;

static int32_t first_night_of(uint32_t id) {
    return FIRST_NIGHT + (int32_t)((id - 1u) * NIGHTS / RECEIPTS);
}

static void deliver(const sales_receipt_t *receipt) {
    bool was_kept = sales_receipt(&g_s, receipt->receipt) != NULL;
    unsigned emitted = sfx_put_receipt(&g_s, receipt, g_out);
    sales_receipt_t accepted = *receipt;
    if (emitted == 1 && g_out[0].h.type == SALES_REJECTED) {
        if (was_kept || sfx_rejected(&g_out[0]).reason != SALES_REJECT_TOO_OLD) g_wrong_refusals++;
        g_refused[receipt->night - FIRST_NIGHT]++;
        g_n_refused++;
        return;
    }
    smodel_normalise(&accepted);
    g_accepted[accepted.receipt] = accepted;
}

static void correct_an_earlier_receipt(uint32_t newest) {
    uint32_t target = newest - smodel_random_below(&g_state, newest);
    int32_t night = g_accepted[target].receipt != 0 ? g_accepted[target].night : first_night_of(target);
    sales_receipt_t correction = smodel_invent(&g_state, target, night);
    deliver(&correction);
}

static void run_seed(uint64_t seed) {
    uint32_t id;
    memset(&g_s, 0, sizeof g_s);
    memset(g_accepted, 0, sizeof g_accepted);
    memset(g_refused, 0, sizeof g_refused);
    g_state = seed;
    g_n_refused = 0;
    g_wrong_refusals = 0;
    for (id = 1; id <= RECEIPTS; id++) {
        sales_receipt_t first = smodel_invent(&g_state, id, first_night_of(id));
        deliver(&first);
        if (smodel_random_below(&g_state, 10) < CORRECTION_IN_TEN) correct_an_earlier_receipt(id);
    }
}

static void expect_from_accepted_states(void) {
    uint32_t id;
    int32_t at;
    memset(g_expected, 0, sizeof g_expected);
    for (at = 0; at < NIGHTS; at++) {
        g_expected[at].night = FIRST_NIGHT + at;
        g_expected[at].source = SALES_SOURCE_RECEIPTS;
        g_expected[at].refused = g_refused[at];
    }
    for (id = 1; id <= RECEIPTS; id++) {
        const sales_receipt_t *last = &g_accepted[id];
        if (last->receipt != 0) smodel_expect(&g_expected[last->night - FIRST_NIGHT], last);
    }
}

static unsigned nights_matching_accepted_receipts(void) {
    unsigned matching = 0;
    int32_t at;
    expect_from_accepted_states();
    for (at = 0; at < NIGHTS; at++) {
        const sales_night_t *record = sales_night(&g_s, FIRST_NIGHT + at);
        if (record != NULL && memcmp(record, &g_expected[at], sizeof *record) == 0 && sfx_income_balances(record)) {
            matching++;
        }
    }
    return matching;
}

static unsigned kept_receipts_in_their_accepted_state(void) {
    unsigned matching = 0;
    uint32_t id;
    for (id = 1; id <= RECEIPTS; id++) {
        const sales_kept_t *kept = sales_receipt(&g_s, id);
        if (kept != NULL && smodel_kept_is(kept, &g_accepted[id])) matching++;
    }
    return matching;
}

static void check_seed(ctest_t *t, uint64_t seed) {
    run_seed(seed);
    CHECK(t, g_n_refused > 0);
    CHECK_EQ_U64(t, g_wrong_refusals, 0);
    CHECK_EQ_U64(t, g_s.n_rejected, g_n_refused);
    CHECK_EQ_U64(t, nights_matching_accepted_receipts(), NIGHTS);
    CHECK_EQ_U64(t, kept_receipts_in_their_accepted_state(), SALES_KEPT_CAP);
    CHECK(t, sales_frozen_up_to(&g_s) >= FIRST_NIGHT);
    CHECK(t, sales_frozen_up_to(&g_s) < first_night_of(RECEIPTS));
}

static void t_corrections_past_the_window_are_refused_and_totals_stay_exact(ctest_t *t) {
    check_seed(t, 3);
    check_seed(t, 424242);
}

CTEST_SUITE("sales_window",
    {"corrections_past_the_window_are_refused_and_totals_stay_exact",
     t_corrections_past_the_window_are_refused_and_totals_stay_exact})
