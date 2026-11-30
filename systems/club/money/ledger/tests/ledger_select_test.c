#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/ledger/tests/lgfx.h"

enum { NIGHT = LGFX_NIGHT, VIEWS = 16 };

static lgfx_store_t g_store;
static ledger_view_t g_views[VIEWS];
static ledger_count_view_t g_counts[VIEWS];
static ledger_totals_t g_totals;

static uint32_t add_typed(uint8_t direction, uint8_t kind, uint8_t category, int32_t amount_cents, int32_t night) {
    ledger_entry_t entry = lgfx_typed(direction, kind, category, amount_cents, night);
    if (kind == LEDGER_KIND_INCOME) entry.till = LEDGER_TILL_BOTH;
    return lgfx_add(&g_store, &entry);
}

static uint32_t add_replacement(uint32_t replaces, int32_t amount_cents, int32_t night) {
    ledger_entry_t entry = lgfx_entry(LEDGER_OUT, amount_cents, night);
    entry.replaces = replaces;
    return lgfx_add(&g_store, &entry);
}

static bool seed(void) {
    bool seeded = true;
    lgfx_reset(&g_store);
    seeded = seeded && add_typed(LEDGER_IN, LEDGER_KIND_OPENING, LEDGER_CATEGORY_OPERATIONS, 100000, NIGHT) == 1;
    seeded = seeded && add_typed(LEDGER_IN, LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS, 39500, NIGHT) == 2;
    seeded = seeded && add_typed(LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_SUPPLIES, 1850, NIGHT) == 3;
    seeded = seeded && lgfx_add_cash(&g_store, LEDGER_OUT, 8000, NIGHT) == 4;
    seeded = seeded && lgfx_add_cash(&g_store, LEDGER_OUT, 6000, NIGHT + 1) == 5;
    seeded = seeded && lgfx_void(&g_store, 5, 0) == 1;
    seeded = seeded && add_replacement(5, 7000, NIGHT + 1) == 6;
    seeded = seeded && add_typed(LEDGER_IN, LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS, 42730, NIGHT + 1) == 7;
    seeded = seeded && lgfx_record_cash(&g_store, NIGHT + 1, 164930, true) == 1;
    seeded = seeded &&
             add_typed(LEDGER_IN, LEDGER_KIND_TRANSFER, LEDGER_CATEGORY_OWNER_TRANSFER, 20000, NIGHT + 2) == 9;
    seeded = seeded && lgfx_record_cash(&g_store, NIGHT + 2, 184930, true) == 2;
    return seeded && add_typed(LEDGER_OUT, LEDGER_KIND_REFUND, LEDGER_CATEGORY_OPERATIONS, 1500, NIGHT + 3) == 10;
}

static size_t lines(const ledger_filter_t *filter, size_t skip, size_t cap, size_t *matched) {
    return ledger_lines(&g_store.ledger, filter, skip, g_views, cap, matched);
}

static void t_lines_come_in_ledger_order_with_the_balance_after_each(ctest_t *t) {
    static const int64_t balances[] = {100000, 139500, 137650, 129650, 129650, 122650,
                                       165380, 165380, 164930, 184930, 184930, 183430};
    ledger_filter_t filter = lgfx_everything();
    size_t matched = 0, slot;
    CHECK(t, seed());
    CHECK_EQ_STR(t, lgfx_order(&g_store.ledger), "e1 e2 e3 e4 e5 e6 e7 c1 e8 e9 c2 e10");
    CHECK_EQ_U64(t, lines(&filter, 0, VIEWS, &matched), 12);
    CHECK_EQ_U64(t, matched, 12);
    for (slot = 0; slot < 12; slot++) CHECK_EQ_I64(t, g_views[slot].balance_cents, balances[slot]);
    CHECK_EQ_I64(t, g_views[7].night, NIGHT + 1);
    CHECK_EQ_U64(t, g_views[7].count, 1);
    CHECK_EQ_U64(t, g_views[7].entry, 0);
    CHECK_EQ_I64(t, ledger_balance(&g_store.ledger), 183430);
    CHECK_EQ_I64(t, ledger_last_night(&g_store.ledger), NIGHT + 3);
}

static void t_lines_page_with_skip_cap_and_matched(ctest_t *t) {
    ledger_filter_t filter = lgfx_everything();
    size_t matched = 0;
    CHECK(t, seed());
    filter.from_night = NIGHT + 1;
    filter.to_night = NIGHT + 1;
    CHECK_EQ_U64(t, lines(&filter, 2, 2, &matched), 2);
    CHECK_EQ_U64(t, matched, 5);
    CHECK_EQ_U64(t, g_views[0].entry, 7);
    CHECK_EQ_U64(t, g_views[1].count, 1);
    CHECK_EQ_I64(t, g_views[1].balance_cents, 165380);
    CHECK_EQ_U64(t, lines(&filter, 5, 2, &matched), 0);
    CHECK_EQ_U64(t, matched, 5);
}

static void t_filters_select_entries_and_leave_out_counts(ctest_t *t) {
    ledger_filter_t filter = lgfx_everything();
    size_t matched = 0;
    CHECK(t, seed());
    filter.with_counts = 0;
    CHECK_EQ_U64(t, lines(&filter, 0, VIEWS, &matched), 10);
    filter.kinds = 1u << LEDGER_KIND_EXPENSE;
    CHECK_EQ_U64(t, lines(&filter, 0, VIEWS, &matched), 4);
    CHECK_EQ_U64(t, g_views[2].entry, 5);
    filter.categories = 1u << LEDGER_CATEGORY_SUPPLIES;
    CHECK_EQ_U64(t, lines(&filter, 0, VIEWS, &matched), 1);
    CHECK_EQ_I64(t, g_views[0].balance_cents, 137650);
    filter = lgfx_everything();
    filter.directions = 1u << LEDGER_IN;
    filter.with_counts = 0;
    CHECK_EQ_U64(t, lines(&filter, 0, VIEWS, &matched), 4);
    CHECK_EQ_U64(t, g_views[3].entry, 9);
}

static void t_bad_line_arguments_give_nothing(ctest_t *t) {
    ledger_filter_t filter = lgfx_everything();
    size_t matched = 9;
    CHECK(t, seed());
    CHECK_EQ_U64(t, ledger_lines(NULL, &filter, 0, g_views, VIEWS, &matched), 0);
    CHECK_EQ_U64(t, matched, 0);
    matched = 9;
    CHECK_EQ_U64(t, ledger_lines(&g_store.ledger, NULL, 0, g_views, VIEWS, &matched), 0);
    CHECK_EQ_U64(t, matched, 0);
    CHECK_EQ_U64(t, ledger_lines(&g_store.ledger, &filter, 0, NULL, VIEWS, &matched), 0);
    CHECK_EQ_U64(t, ledger_lines(&g_store.ledger, &filter, 0, g_views, 0, &matched), 0);
    CHECK_EQ_U64(t, ledger_lines(&g_store.ledger, &filter, 0, g_views, VIEWS, NULL), 0);
    filter.from_night = NIGHT + 1;
    filter.to_night = NIGHT;
    matched = 9;
    CHECK_EQ_U64(t, ledger_lines(&g_store.ledger, &filter, 0, g_views, VIEWS, &matched), 0);
    CHECK_EQ_U64(t, matched, 0);
}

static void t_record_selectors_refuse_bad_input(ctest_t *t) {
    CHECK(t, seed());
    CHECK(t, ledger_entry(NULL, 1) == NULL);
    CHECK(t, ledger_entry(&g_store.ledger, 0) == NULL);
    CHECK(t, ledger_entry(&g_store.ledger, 11) == NULL);
    CHECK(t, ledger_count(&g_store.ledger, 3) == NULL);
    CHECK(t, ledger_count(NULL, 1) == NULL);
    CHECK(t, ledger_void(&g_store.ledger, 4) == NULL);
    CHECK(t, ledger_void(NULL, 5) == NULL);
    CHECK_EQ_U64(t, ledger_replaced_entry(&g_store.ledger, 6), 5);
    CHECK_EQ_U64(t, ledger_replaced_entry(NULL, 6), 0);
    CHECK_EQ_U64(t, ledger_corrected_count(&g_store.ledger, 8), 1);
    CHECK_EQ_U64(t, ledger_corrected_count(&g_store.ledger, 9), 0);
    CHECK_EQ_U64(t, ledger_corrected_count(NULL, 8), 0);
    CHECK_EQ_U64(t, ledger_imported_entry(NULL, NIGHT, 1), 0);
    CHECK_EQ_U64(t, ledger_imported_count(NULL, NIGHT, 1), 0);
    CHECK_EQ_U64(t, ledger_counterparty(NULL, 1).len, 0);
    CHECK_EQ_U64(t, ledger_counterparty(&g_store.texts, 8).len, 0);
    CHECK_EQ_U64(t, ledger_note(&g_store.texts, 1).len, 0);
    CHECK(t, !ledger_note_complete(&g_store.texts, 1));
    CHECK(t, !ledger_count_note_complete(NULL, 1));
    CHECK_EQ_U64(t, ledger_count_note(&g_store.texts, 1).len, 0);
    CHECK_EQ_U64(t, ledger_void_reason(&g_store.ledger, &g_store.texts, 4).len, 0);
    CHECK_EQ_U64(t, ledger_void_reason(&g_store.ledger, NULL, 5).len, 0);
    CHECK_EQ_I64(t, ledger_balance(NULL), 0);
    CHECK_EQ_I64(t, ledger_balance_after(NULL, NIGHT), 0);
    CHECK_EQ_I64(t, ledger_last_night(NULL), 0);
}

static void t_balance_after_a_night_counts_live_entries_up_to_it(ctest_t *t) {
    CHECK(t, seed());
    CHECK_EQ_I64(t, ledger_balance_after(&g_store.ledger, NIGHT - 1), 0);
    CHECK_EQ_I64(t, ledger_balance_after(&g_store.ledger, NIGHT), 129650);
    CHECK_EQ_I64(t, ledger_balance_after(&g_store.ledger, NIGHT + 1), 164930);
    CHECK_EQ_I64(t, ledger_balance_after(&g_store.ledger, NIGHT + 2), 184930);
    CHECK_EQ_I64(t, ledger_balance_after(&g_store.ledger, LEDGER_NIGHT_MAX), 183430);
}

static void t_count_views_give_the_previous_count_and_the_figures_since(ctest_t *t) {
    ledger_count_view_t view;
    CHECK(t, seed());
    CHECK(t, ledger_count_view(&g_store.ledger, 1, &view));
    CHECK_EQ_U64(t, view.previous, 0);
    CHECK_EQ_I64(t, view.book_cents, 165380);
    CHECK_EQ_I64(t, view.difference_cents, -450);
    CHECK_EQ_I64(t, view.since_in_cents, 182230);
    CHECK_EQ_I64(t, view.since_out_cents, 16850);
    CHECK_EQ_U64(t, view.since_entries, 6);
    CHECK_EQ_U64(t, view.since_voided, 1);
    CHECK(t, ledger_count_view(&g_store.ledger, 2, &view));
    CHECK_EQ_U64(t, view.previous, 1);
    CHECK_EQ_I64(t, view.book_cents, 184930);
    CHECK_EQ_I64(t, view.difference_cents, 0);
    CHECK_EQ_I64(t, view.since_in_cents, 20000);
    CHECK_EQ_I64(t, view.since_out_cents, 0);
    CHECK_EQ_U64(t, view.since_entries, 1);
    CHECK(t, !ledger_count_view(&g_store.ledger, 3, &view));
    CHECK(t, !ledger_count_view(NULL, 1, &view));
    CHECK(t, !ledger_count_view(&g_store.ledger, 1, NULL));
}

static void t_last_count_and_counts_between_page_in_order(ctest_t *t) {
    size_t matched = 0;
    CHECK(t, seed());
    CHECK_EQ_U64(t, ledger_last_count(&g_store.ledger, NIGHT), 0);
    CHECK_EQ_U64(t, ledger_last_count(&g_store.ledger, NIGHT + 1), 1);
    CHECK_EQ_U64(t, ledger_last_count(&g_store.ledger, NIGHT + 5), 2);
    CHECK_EQ_U64(t, ledger_last_count(NULL, NIGHT + 5), 0);
    CHECK_EQ_U64(t, ledger_counts_between(&g_store.ledger, NIGHT, NIGHT + 3, 0, g_counts, VIEWS, &matched), 2);
    CHECK_EQ_U64(t, matched, 2);
    CHECK_EQ_U64(t, g_counts[1].count, 2);
    CHECK_EQ_U64(t, ledger_counts_between(&g_store.ledger, NIGHT, NIGHT + 3, 1, g_counts, 1, &matched), 1);
    CHECK_EQ_U64(t, g_counts[0].count, 2);
    CHECK_EQ_U64(t, g_counts[0].previous, 1);
    CHECK_EQ_U64(t, ledger_counts_between(&g_store.ledger, NIGHT + 2, NIGHT + 2, 0, g_counts, 1, &matched), 1);
    CHECK_EQ_U64(t, matched, 1);
    CHECK_EQ_U64(t, ledger_counts_between(&g_store.ledger, NIGHT + 3, NIGHT, 0, g_counts, 1, &matched), 0);
    CHECK_EQ_U64(t, matched, 0);
    CHECK_EQ_U64(t, ledger_counts_between(&g_store.ledger, NIGHT, NIGHT + 3, 0, g_counts, 0, &matched), 0);
    CHECK_EQ_U64(t, ledger_counts_between(NULL, NIGHT, NIGHT + 3, 0, g_counts, 1, &matched), 0);
}

static void t_totals_sum_live_entries_per_cell(ctest_t *t) {
    ledger_totals_t *totals = &g_totals;
    CHECK(t, seed());
    CHECK(t, ledger_totals(&g_store.ledger, NIGHT, NIGHT + 1, totals));
    CHECK_EQ_I64(t, totals->opening_cents, 0);
    CHECK_EQ_I64(t, totals->closing_cents, 164930);
    CHECK_EQ_I64(t, totals->in_cents, 182230);
    CHECK_EQ_U64(t, totals->in_entries, 3);
    CHECK_EQ_I64(t, totals->out_cents, 17300);
    CHECK_EQ_U64(t, totals->out_entries, 4);
    CHECK_EQ_U64(t, totals->voided, 1);
    CHECK_EQ_I64(t, totals->till_cents, 82230);
    CHECK_EQ_U64(t, totals->till_entries, 2);
    CHECK_EQ_U64(t, totals->counts, 1);
    CHECK_EQ_I64(t, totals->cents[LEDGER_IN][LEDGER_KIND_OPENING][LEDGER_CATEGORY_OPERATIONS], 100000);
    CHECK_EQ_I64(t, totals->cents[LEDGER_IN][LEDGER_KIND_INCOME][LEDGER_CATEGORY_OPERATIONS], 82230);
    CHECK_EQ_U64(t, totals->entries[LEDGER_IN][LEDGER_KIND_INCOME][LEDGER_CATEGORY_OPERATIONS], 2);
    CHECK_EQ_I64(t, totals->cents[LEDGER_OUT][LEDGER_KIND_EXPENSE][LEDGER_CATEGORY_SUPPLIES], 1850);
    CHECK_EQ_I64(t, totals->cents[LEDGER_OUT][LEDGER_KIND_EXPENSE][LEDGER_CATEGORY_OPERATIONS], 15000);
    CHECK_EQ_U64(t, totals->entries[LEDGER_OUT][LEDGER_KIND_EXPENSE][LEDGER_CATEGORY_OPERATIONS], 2);
    CHECK_EQ_I64(t, totals->cents[LEDGER_OUT][LEDGER_KIND_CORRECTION][LEDGER_CATEGORY_COUNT_RECONCILIATION], 450);
    CHECK_EQ_I64(t, totals->cents[LEDGER_IN][LEDGER_KIND_TRANSFER][LEDGER_CATEGORY_OWNER_TRANSFER], 0);
}

static void t_totals_of_one_night_open_with_the_balance_before_it(ctest_t *t) {
    CHECK(t, seed());
    CHECK(t, ledger_totals(&g_store.ledger, NIGHT + 1, NIGHT + 1, &g_totals));
    CHECK_EQ_I64(t, g_totals.opening_cents, 129650);
    CHECK_EQ_I64(t, g_totals.closing_cents, 164930);
    CHECK_EQ_I64(t, g_totals.from_night, NIGHT + 1);
    CHECK_EQ_I64(t, g_totals.to_night, NIGHT + 1);
    CHECK(t, !ledger_totals(&g_store.ledger, NIGHT + 1, NIGHT, &g_totals));
    CHECK(t, !ledger_totals(NULL, NIGHT, NIGHT, &g_totals));
    CHECK(t, !ledger_totals(&g_store.ledger, NIGHT, NIGHT, NULL));
}

static void t_till_cash_and_till_entry_skip_voided_takings(ctest_t *t) {
    CHECK(t, seed());
    CHECK_EQ_I64(t, ledger_till_cash(&g_store.ledger, NIGHT), 39500);
    CHECK_EQ_U64(t, ledger_till_entry(&g_store.ledger, NIGHT), 2);
    CHECK_EQ_I64(t, ledger_till_cash(&g_store.ledger, NIGHT + 1), 42730);
    CHECK_EQ_U64(t, ledger_till_entry(&g_store.ledger, NIGHT + 1), 7);
    CHECK_EQ_U64(t, ledger_till_entry(&g_store.ledger, NIGHT + 2), 0);
    CHECK_EQ_U64(t, lgfx_void(&g_store, 7, LEDGER_FLAG_BEFORE_COUNT), 2);
    CHECK_EQ_I64(t, ledger_till_cash(&g_store.ledger, NIGHT + 1), 0);
    CHECK_EQ_U64(t, ledger_till_entry(&g_store.ledger, NIGHT + 1), 0);
    CHECK_EQ_I64(t, ledger_till_cash(NULL, NIGHT), 0);
    CHECK_EQ_U64(t, ledger_till_entry(NULL, NIGHT), 0);
}

CTEST_SUITE("ledger_select",
    {"lines_come_in_ledger_order_with_the_balance_after_each",
     t_lines_come_in_ledger_order_with_the_balance_after_each},
    {"lines_page_with_skip_cap_and_matched", t_lines_page_with_skip_cap_and_matched},
    {"filters_select_entries_and_leave_out_counts", t_filters_select_entries_and_leave_out_counts},
    {"bad_line_arguments_give_nothing", t_bad_line_arguments_give_nothing},
    {"record_selectors_refuse_bad_input", t_record_selectors_refuse_bad_input},
    {"balance_after_a_night_counts_live_entries_up_to_it", t_balance_after_a_night_counts_live_entries_up_to_it},
    {"count_views_give_the_previous_count_and_the_figures_since",
     t_count_views_give_the_previous_count_and_the_figures_since},
    {"last_count_and_counts_between_page_in_order", t_last_count_and_counts_between_page_in_order},
    {"totals_sum_live_entries_per_cell", t_totals_sum_live_entries_per_cell},
    {"totals_of_one_night_open_with_the_balance_before_it", t_totals_of_one_night_open_with_the_balance_before_it},
    {"till_cash_and_till_entry_skip_voided_takings", t_till_cash_and_till_entry_skip_voided_takings})
