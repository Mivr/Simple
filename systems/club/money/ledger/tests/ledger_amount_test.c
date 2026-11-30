#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/ledger/tests/lgfx.h"

enum { NIGHT = LGFX_NIGHT };

static const int64_t k_full_of_max = (int64_t)LEDGER_ENTRIES_CAP * LEDGER_ENTRY_MAX_CENTS;

static lgfx_store_t g_store;
static ledger_totals_t g_totals;

static bool fill_with(uint8_t direction, int32_t amount_cents) {
    uint32_t slot;
    for (slot = 0; slot < LEDGER_ENTRIES_CAP; slot++) {
        if (lgfx_add_cash(&g_store, direction, amount_cents, NIGHT) != slot + 1u) return false;
    }
    return true;
}

static int64_t difference_of(uint32_t count) {
    ledger_count_view_t view;
    return ledger_count_view(&g_store.ledger, count, &view) ? view.difference_cents : INT64_MIN;
}

static uint8_t count_refusal(const ledger_count_t *count) {
    return lgfx_refusal(&g_store, LEDGER_RECORD_COUNT, count, sizeof *count);
}

static void t_the_largest_amounts_are_accepted_and_one_cent_more_refused(ctest_t *t) {
    ledger_entry_t entry = lgfx_entry(LEDGER_OUT, LEDGER_ENTRY_MAX_CENTS + 1, NIGHT);
    ledger_entry_t imported = lgfx_imported(LEDGER_IN, LEDGER_ENTRY_MAX_CENTS + 1, NIGHT, 1);
    lgfx_reset(&g_store);
    CHECK_EQ_U64(t, lgfx_refusal(&g_store, LEDGER_ADD_ENTRY, &entry, sizeof entry), LEDGER_REJECT_BAD_AMOUNT);
    CHECK_EQ_U64(t, lgfx_refusal(&g_store, LEDGER_PUT_IMPORTED_ENTRY, &imported, sizeof imported),
                 LEDGER_REJECT_BAD_AMOUNT);
    entry.amount_cents = LEDGER_ENTRY_MAX_CENTS;
    imported.amount_cents = LEDGER_ENTRY_MAX_CENTS;
    CHECK_EQ_U64(t, lgfx_add(&g_store, &entry), 1);
    CHECK_EQ_U64(t, lgfx_import(&g_store, &imported), 2);
    CHECK_EQ_I64(t, ledger_balance(&g_store.ledger), 0);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT, LEDGER_COUNT_MAX_CENTS + 1, false), 0);
    CHECK_EQ_U64(t, lgfx_last_reason(), LEDGER_REJECT_BAD_AMOUNT);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT, LEDGER_COUNT_MAX_CENTS, false), 1);
    CHECK_EQ_I64(t, difference_of(1), LEDGER_COUNT_MAX_CENTS);
}

static void t_pieces_up_to_the_count_limit_are_summed_in_64_bits(ctest_t *t) {
    ledger_count_t count = lgfx_count(NIGHT, LEDGER_COUNT_MAX_CENTS, false);
    size_t slot;
    lgfx_reset(&g_store);
    count.flags = LEDGER_COUNT_HAS_PIECES;
    for (slot = 0; slot < LEDGER_DENOMINATIONS; slot++) count.pieces[slot] = LEDGER_PIECES_MAX;
    CHECK_EQ_U64(t, count_refusal(&count), LEDGER_REJECT_BAD_AMOUNT);
    memset(count.pieces, 0, sizeof count.pieces);
    count.pieces[0] = 200;
    CHECK_EQ_U64(t, lgfx_record(&g_store, &count), 1);
    count.pieces[0] = 199;
    count.pieces[1] = 2;
    count.pieces[8] = 9999;
    count.coins_cents = 10000000 - 199 * 50000 - 2 * 20000 - 9999 * 100;
    CHECK(t, count.coins_cents < 0);
    CHECK_EQ_U64(t, count_refusal(&count), LEDGER_REJECT_BAD_AMOUNT);
}

static void t_a_balance_may_go_negative_and_a_count_settles_it(ctest_t *t) {
    lgfx_reset(&g_store);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_OUT, 5000, NIGHT), 1);
    CHECK_EQ_I64(t, ledger_balance(&g_store.ledger), -5000);
    CHECK_EQ_I64(t, ledger_balance_after(&g_store.ledger, NIGHT), -5000);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT, 0, true), 1);
    CHECK_EQ_I64(t, ledger_count(&g_store.ledger, 1)->book_cents, -5000);
    CHECK_EQ_I64(t, difference_of(1), 5000);
    CHECK_EQ_U64(t, ledger_entry(&g_store.ledger, 2)->direction, LEDGER_IN);
    CHECK_EQ_I64(t, ledger_entry(&g_store.ledger, 2)->amount_cents, 5000);
    CHECK_EQ_I64(t, ledger_balance(&g_store.ledger), 0);
}

static void t_a_difference_of_exactly_the_limit_settles_both_ways(ctest_t *t) {
    lgfx_reset(&g_store);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT, LEDGER_ENTRY_MAX_CENTS, true), 1);
    CHECK_EQ_I64(t, ledger_balance(&g_store.ledger), LEDGER_ENTRY_MAX_CENTS);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT, 0, true), 2);
    CHECK_EQ_U64(t, ledger_entry(&g_store.ledger, 2)->direction, LEDGER_OUT);
    CHECK_EQ_I64(t, ledger_balance(&g_store.ledger), 0);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_IN, LEDGER_ENTRY_MAX_CENTS, NIGHT), 3);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_IN, 1, NIGHT), 4);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT, 0, true), 0);
    CHECK_EQ_U64(t, lgfx_last_reason(), LEDGER_REJECT_BAD_AMOUNT);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT, 0, false), 3);
    CHECK_EQ_I64(t, difference_of(3), -(int64_t)LEDGER_ENTRY_MAX_CENTS - 1);
}

static void t_a_full_ledger_of_the_largest_takings_stays_exact_beyond_32_bits(ctest_t *t) {
    lgfx_reset(&g_store);
    CHECK(t, fill_with(LEDGER_IN, LEDGER_ENTRY_MAX_CENTS));
    CHECK(t, k_full_of_max > INT32_MAX);
    CHECK_EQ_I64(t, ledger_balance(&g_store.ledger), k_full_of_max);
    CHECK_EQ_I64(t, ledger_balance_after(&g_store.ledger, NIGHT), k_full_of_max);
    CHECK(t, ledger_totals(&g_store.ledger, NIGHT, NIGHT, &g_totals));
    CHECK_EQ_I64(t, g_totals.in_cents, k_full_of_max);
    CHECK_EQ_I64(t, g_totals.cents[LEDGER_IN][LEDGER_KIND_INCOME][LEDGER_CATEGORY_OPERATIONS], k_full_of_max);
    CHECK_EQ_U64(t, g_totals.in_entries, LEDGER_ENTRIES_CAP);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT, LEDGER_COUNT_MAX_CENTS, true), 0);
    CHECK_EQ_U64(t, lgfx_last_reason(), LEDGER_REJECT_BAD_AMOUNT);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT, LEDGER_COUNT_MAX_CENTS, false), 1);
    CHECK_EQ_I64(t, ledger_count(&g_store.ledger, 1)->book_cents, k_full_of_max);
    CHECK_EQ_I64(t, difference_of(1), LEDGER_COUNT_MAX_CENTS - k_full_of_max);
}

static void t_a_full_ledger_of_the_largest_payouts_stays_exact_and_negative(ctest_t *t) {
    ledger_filter_t filter = lgfx_everything();
    ledger_view_t view;
    size_t matched = 0;
    lgfx_reset(&g_store);
    CHECK(t, fill_with(LEDGER_OUT, LEDGER_ENTRY_MAX_CENTS));
    CHECK_EQ_I64(t, ledger_balance(&g_store.ledger), -k_full_of_max);
    CHECK_EQ_U64(t, ledger_lines(&g_store.ledger, &filter, LEDGER_ENTRIES_CAP - 1u, &view, 1, &matched), 1);
    CHECK_EQ_U64(t, matched, LEDGER_ENTRIES_CAP);
    CHECK_EQ_I64(t, view.balance_cents, -k_full_of_max);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT, 0, false), 1);
    CHECK_EQ_I64(t, difference_of(1), k_full_of_max);
    CHECK(t, ledger_totals(&g_store.ledger, NIGHT, NIGHT, &g_totals));
    CHECK_EQ_I64(t, g_totals.out_cents, k_full_of_max);
    CHECK_EQ_I64(t, g_totals.closing_cents, -k_full_of_max);
}

CTEST_SUITE("ledger_amount",
    {"the_largest_amounts_are_accepted_and_one_cent_more_refused",
     t_the_largest_amounts_are_accepted_and_one_cent_more_refused},
    {"pieces_up_to_the_count_limit_are_summed_in_64_bits", t_pieces_up_to_the_count_limit_are_summed_in_64_bits},
    {"a_balance_may_go_negative_and_a_count_settles_it", t_a_balance_may_go_negative_and_a_count_settles_it},
    {"a_difference_of_exactly_the_limit_settles_both_ways", t_a_difference_of_exactly_the_limit_settles_both_ways},
    {"a_full_ledger_of_the_largest_takings_stays_exact_beyond_32_bits",
     t_a_full_ledger_of_the_largest_takings_stays_exact_beyond_32_bits},
    {"a_full_ledger_of_the_largest_payouts_stays_exact_and_negative",
     t_a_full_ledger_of_the_largest_payouts_stays_exact_and_negative})
