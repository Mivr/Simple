#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_ledger_shared/tests/ledger_scene.h"

enum { NIGHT = SCENE_NIGHT, VIEWS = 16 };

static money_ledger_shared_ledger book;
static money_ledger_shared_view views[VIEWS];
static money_ledger_shared_count_view counts[VIEWS];
static money_ledger_shared_totals totals_held;

typedef struct shape {
    uint8_t direction;
    uint8_t kind;
    uint8_t category;
} shape;

static const shape opening = {LEDGER_SHARED_IN, LEDGER_SHARED_KIND_OPENING, LEDGER_SHARED_CATEGORY_OPERATIONS};
static const shape income = {LEDGER_SHARED_IN, LEDGER_SHARED_KIND_INCOME, LEDGER_SHARED_CATEGORY_OPERATIONS};
static const shape supplies = {LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_EXPENSE, LEDGER_SHARED_CATEGORY_SUPPLIES};
static const shape owner = {LEDGER_SHARED_IN, LEDGER_SHARED_KIND_TRANSFER, LEDGER_SHARED_CATEGORY_OWNER_TRANSFER};
static const shape refund = {LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_REFUND, LEDGER_SHARED_CATEGORY_OPERATIONS};

static uint32_t add_typed(const shape *held, int32_t amount_cents, int32_t night) {
    ledger_scene_entry given = ledger_scene_typed(held->direction, held->kind, held->category, amount_cents);
    given.night = night;
    if (held->kind == LEDGER_SHARED_KIND_INCOME) given.till = LEDGER_SHARED_TILL_BOTH;
    return ledger_scene_add(&book, &given);
}

static uint32_t add_replacement(uint32_t replaces, int32_t amount_cents, int32_t night) {
    ledger_scene_entry given = ledger_scene_given(LEDGER_SHARED_OUT, amount_cents, night);
    given.replaces = replaces;
    return ledger_scene_add(&book, &given);
}

static bool seed_entries(void) {
    bool seeded = add_typed(&opening, 100000, NIGHT) == 1;
    seeded = seeded && add_typed(&income, 39500, NIGHT) == 2;
    seeded = seeded && add_typed(&supplies, 1850, NIGHT) == 3;
    seeded = seeded && ledger_scene_cash(&book, LEDGER_SHARED_OUT, 8000, NIGHT) == 4;
    seeded = seeded && ledger_scene_cash(&book, LEDGER_SHARED_OUT, 6000, NIGHT + 1) == 5;
    seeded = seeded && ledger_scene_void(&book, 5, "typo") == 1;
    seeded = seeded && add_replacement(5, 7000, NIGHT + 1) == 6;
    return seeded && add_typed(&income, 42730, NIGHT + 1) == 7;
}

static bool seed(void) {
    bool seeded;
    ledger_scene_reset(&book);
    seeded = seed_entries() && ledger_scene_record_cash(&book, NIGHT + 1, 164930, true) == 1;
    seeded = seeded && add_typed(&owner, 20000, NIGHT + 2) == 9;
    seeded = seeded && ledger_scene_record_cash(&book, NIGHT + 2, 184930, true) == 2;
    return seeded && add_typed(&refund, 1500, NIGHT + 3) == 10;
}

static size_t lines(const money_ledger_shared_filter *filter, size_t skip, size_t cap, size_t *matched) {
    money_ledger_shared_page page = {.skip = skip, .cap = cap};
    size_t written = money_ledger_shared_lines(&book, filter, &page, views);
    *matched = page.matched;
    return written;
}

static size_t counts_in(const money_ledger_shared_range *range, size_t skip, size_t cap, size_t *matched) {
    money_ledger_shared_page page = {.skip = skip, .cap = cap};
    size_t written = money_ledger_shared_counts_between(&book, range, &page, counts);
    *matched = page.matched;
    return written;
}

static void t_lines_come_in_ledger_order_with_the_balance_after_each(ctest_t *test) {
    static const int64_t balances[] = {100000, 139500, 137650, 129650, 129650, 122650,
                                       165380, 165380, 164930, 184930, 184930, 183430};
    money_ledger_shared_filter filter = ledger_scene_everything();
    size_t matched = 0, slot;
    CHECK(test, seed());
    CHECK_EQ_STR(test, ledger_scene_order(&book), "e1 e2 e3 e4 e5 e6 e7 c1 e8 e9 c2 e10");
    CHECK_EQ_U64(test, lines(&filter, 0, VIEWS, &matched), 12);
    CHECK_EQ_U64(test, matched, 12);
    for (slot = 0; slot < 12; slot++) CHECK_EQ_I64(test, views[slot].balance_cents, balances[slot]);
    CHECK_EQ_I64(test, views[7].night, NIGHT + 1);
    CHECK_EQ_U64(test, views[7].count, 1);
    CHECK_EQ_U64(test, views[7].entry, 0);
    CHECK_EQ_I64(test, money_ledger_shared_balance(&book), 183430);
    CHECK_EQ_I64(test, money_ledger_shared_last_night(&book), NIGHT + 3);
}

static void t_lines_page_with_skip_cap_and_matched(ctest_t *test) {
    money_ledger_shared_filter filter = ledger_scene_everything();
    size_t matched = 0;
    CHECK(test, seed());
    filter.from_night = NIGHT + 1;
    filter.to_night = NIGHT + 1;
    CHECK_EQ_U64(test, lines(&filter, 2, 2, &matched), 2);
    CHECK_EQ_U64(test, matched, 5);
    CHECK_EQ_U64(test, views[0].entry, 7);
    CHECK_EQ_U64(test, views[1].count, 1);
    CHECK_EQ_I64(test, views[1].balance_cents, 165380);
    CHECK_EQ_U64(test, lines(&filter, 5, 2, &matched), 0);
    CHECK_EQ_U64(test, matched, 5);
}

static void t_filters_select_entries_and_leave_out_counts(ctest_t *test) {
    money_ledger_shared_filter filter = ledger_scene_everything();
    size_t matched = 0;
    CHECK(test, seed());
    filter.with_counts = 0;
    CHECK_EQ_U64(test, lines(&filter, 0, VIEWS, &matched), 10);
    filter.kinds = 1u << LEDGER_SHARED_KIND_EXPENSE;
    CHECK_EQ_U64(test, lines(&filter, 0, VIEWS, &matched), 4);
    CHECK_EQ_U64(test, views[2].entry, 5);
    filter.categories = 1u << LEDGER_SHARED_CATEGORY_SUPPLIES;
    CHECK_EQ_U64(test, lines(&filter, 0, VIEWS, &matched), 1);
    CHECK_EQ_I64(test, views[0].balance_cents, 137650);
    filter = ledger_scene_everything();
    filter.directions = 1u << LEDGER_SHARED_IN;
    filter.with_counts = 0;
    CHECK_EQ_U64(test, lines(&filter, 0, VIEWS, &matched), 4);
    CHECK_EQ_U64(test, views[3].entry, 9);
}

static void t_bad_line_arguments_give_nothing(ctest_t *test) {
    money_ledger_shared_filter filter = ledger_scene_everything();
    money_ledger_shared_page page = {.skip = 0, .cap = VIEWS, .matched = 9};
    CHECK(test, seed());
    CHECK_EQ_U64(test, money_ledger_shared_lines(NULL, &filter, &page, views), 0);
    CHECK_EQ_U64(test, page.matched, 0);
    page.matched = 9;
    CHECK_EQ_U64(test, money_ledger_shared_lines(&book, NULL, &page, views), 0);
    CHECK_EQ_U64(test, page.matched, 0);
    CHECK_EQ_U64(test, money_ledger_shared_lines(&book, &filter, &page, NULL), 0);
    CHECK_EQ_U64(test, money_ledger_shared_lines(&book, &filter, NULL, views), 0);
    page.cap = 0;
    CHECK_EQ_U64(test, money_ledger_shared_lines(&book, &filter, &page, views), 0);
    page.cap = VIEWS;
    filter.from_night = NIGHT + 1;
    filter.to_night = NIGHT;
    page.matched = 9;
    CHECK_EQ_U64(test, money_ledger_shared_lines(&book, &filter, &page, views), 0);
    CHECK_EQ_U64(test, page.matched, 0);
}

static void t_record_selectors_refuse_bad_input(ctest_t *test) {
    CHECK(test, seed());
    CHECK(test, money_ledger_shared_entry(NULL, 1) == NULL);
    CHECK(test, money_ledger_shared_entry(&book, 0) == NULL);
    CHECK(test, money_ledger_shared_entry(&book, 11) == NULL);
    CHECK(test, money_ledger_shared_count_of(&book, 3) == NULL);
    CHECK(test, money_ledger_shared_count_of(NULL, 1) == NULL);
    CHECK(test, money_ledger_shared_void_of(&book, 4) == NULL);
    CHECK(test, money_ledger_shared_void_of(NULL, 5) == NULL);
    CHECK_EQ_U64(test, money_ledger_shared_replaced_entry(&book, 6), 5);
    CHECK_EQ_U64(test, money_ledger_shared_replaced_entry(NULL, 6), 0);
}

static void t_link_selectors_refuse_bad_input(ctest_t *test) {
    CHECK(test, seed());
    CHECK_EQ_U64(test, money_ledger_shared_corrected_count(&book, 8), 1);
    CHECK_EQ_U64(test, money_ledger_shared_corrected_count(&book, 9), 0);
    CHECK_EQ_U64(test, money_ledger_shared_corrected_count(NULL, 8), 0);
    CHECK_EQ_U64(test, money_ledger_shared_imported_entry(NULL, NIGHT, 1), 0);
    CHECK_EQ_U64(test, money_ledger_shared_imported_count(NULL, NIGHT, 1), 0);
    CHECK_EQ_I64(test, money_ledger_shared_balance(NULL), 0);
    CHECK_EQ_I64(test, money_ledger_shared_balance_after(NULL, NIGHT), 0);
    CHECK_EQ_I64(test, money_ledger_shared_last_night(NULL), 0);
}

static void t_text_selectors_refuse_bad_input(ctest_t *test) {
    CHECK(test, seed());
    CHECK_EQ_U64(test, money_ledger_shared_counterparty(NULL, 1).len, 0);
    CHECK_EQ_U64(test, money_ledger_shared_counterparty(&book, 8).len, 0);
    CHECK_EQ_U64(test, money_ledger_shared_note(&book, 1).len, 0);
    CHECK(test, !money_ledger_shared_note_complete(&book, 1));
    CHECK(test, !money_ledger_shared_count_note_complete(NULL, 1));
    CHECK_EQ_U64(test, money_ledger_shared_count_note(&book, 1).len, 0);
    CHECK_EQ_U64(test, money_ledger_shared_void_reason(&book, 4).len, 0);
    CHECK(test, ledger_scene_text_is(money_ledger_shared_void_reason(&book, 5), "typo"));
    CHECK_EQ_U64(test, money_ledger_shared_void_reason(NULL, 5).len, 0);
}

static void t_balance_after_a_night_counts_live_entries_up_to_it(ctest_t *test) {
    CHECK(test, seed());
    CHECK_EQ_I64(test, money_ledger_shared_balance_after(&book, NIGHT - 1), 0);
    CHECK_EQ_I64(test, money_ledger_shared_balance_after(&book, NIGHT), 129650);
    CHECK_EQ_I64(test, money_ledger_shared_balance_after(&book, NIGHT + 1), 164930);
    CHECK_EQ_I64(test, money_ledger_shared_balance_after(&book, NIGHT + 2), 184930);
    CHECK_EQ_I64(test, money_ledger_shared_balance_after(&book, LEDGER_SHARED_NIGHT_MAX), 183430);
}

static void t_count_views_give_the_previous_count_and_the_figures_since(ctest_t *test) {
    money_ledger_shared_count_view view;
    CHECK(test, seed());
    CHECK(test, money_ledger_shared_count_view_of(&book, 1, &view));
    CHECK_EQ_U64(test, view.previous, 0);
    CHECK_EQ_I64(test, view.book_cents, 165380);
    CHECK_EQ_I64(test, view.difference_cents, -450);
    CHECK_EQ_I64(test, view.since_in_cents, 182230);
    CHECK_EQ_I64(test, view.since_out_cents, 16850);
    CHECK_EQ_U64(test, view.since_entries, 6);
    CHECK_EQ_U64(test, view.since_voided, 1);
    CHECK(test, money_ledger_shared_count_view_of(&book, 2, &view));
    CHECK_EQ_U64(test, view.previous, 1);
    CHECK_EQ_I64(test, view.book_cents, 184930);
    CHECK_EQ_I64(test, view.difference_cents, 0);
    CHECK_EQ_I64(test, view.since_in_cents, 20000);
    CHECK_EQ_I64(test, view.since_out_cents, 0);
    CHECK_EQ_U64(test, view.since_entries, 1);
    CHECK(test, !money_ledger_shared_count_view_of(&book, 3, &view));
    CHECK(test, !money_ledger_shared_count_view_of(NULL, 1, &view));
    CHECK(test, !money_ledger_shared_count_view_of(&book, 1, NULL));
}

static void t_last_count_and_counts_between_page_in_order(ctest_t *test) {
    size_t matched = 0;
    money_ledger_shared_range all = {NIGHT, NIGHT + 3};
    money_ledger_shared_range one = {NIGHT + 2, NIGHT + 2};
    money_ledger_shared_range backwards = {NIGHT + 3, NIGHT};
    CHECK(test, seed());
    CHECK_EQ_U64(test, money_ledger_shared_last_count(&book, NIGHT), 0);
    CHECK_EQ_U64(test, money_ledger_shared_last_count(&book, NIGHT + 1), 1);
    CHECK_EQ_U64(test, money_ledger_shared_last_count(&book, NIGHT + 5), 2);
    CHECK_EQ_U64(test, money_ledger_shared_last_count(NULL, NIGHT + 5), 0);
    CHECK_EQ_U64(test, counts_in(&all, 0, VIEWS, &matched), 2);
    CHECK_EQ_U64(test, matched, 2);
    CHECK_EQ_U64(test, counts[1].count, 2);
    CHECK_EQ_U64(test, counts_in(&all, 1, 1, &matched), 1);
    CHECK_EQ_U64(test, counts[0].count | (counts[0].previous << 8), 2 | (1u << 8));
    CHECK_EQ_U64(test, counts_in(&one, 0, 1, &matched), 1);
    CHECK_EQ_U64(test, matched, 1);
    CHECK_EQ_U64(test, counts_in(&backwards, 0, 1, &matched), 0);
    CHECK_EQ_U64(test, matched, 0);
    CHECK_EQ_U64(test, counts_in(&all, 0, 0, &matched), 0);
}

static void t_counts_between_refuses_missing_arguments(ctest_t *test) {
    money_ledger_shared_range range = {NIGHT, NIGHT + 3};
    money_ledger_shared_page page = {.skip = 0, .cap = 1, .matched = 9};
    CHECK(test, seed());
    CHECK_EQ_U64(test, money_ledger_shared_counts_between(NULL, &range, &page, counts), 0);
    CHECK_EQ_U64(test, page.matched, 0);
    CHECK_EQ_U64(test, money_ledger_shared_counts_between(&book, NULL, &page, counts), 0);
    CHECK_EQ_U64(test, money_ledger_shared_counts_between(&book, &range, NULL, counts), 0);
    CHECK_EQ_U64(test, money_ledger_shared_counts_between(&book, &range, &page, NULL), 0);
}

static void t_totals_sum_live_entries_per_cell(ctest_t *test) {
    money_ledger_shared_totals *totals = &totals_held;
    CHECK(test, seed());
    CHECK(test, money_ledger_shared_totals_of(&book, NIGHT, NIGHT + 1, totals));
    CHECK_EQ_I64(test, totals->opening_cents, 0);
    CHECK_EQ_I64(test, totals->closing_cents, 164930);
    CHECK_EQ_I64(test, totals->in_cents, 182230);
    CHECK_EQ_U64(test, totals->in_entries, 3);
    CHECK_EQ_I64(test, totals->out_cents, 17300);
    CHECK_EQ_U64(test, totals->out_entries, 4);
    CHECK_EQ_U64(test, totals->voided, 1);
    CHECK_EQ_I64(test, totals->till_cents, 82230);
    CHECK_EQ_U64(test, totals->till_entries, 2);
    CHECK_EQ_U64(test, totals->counts, 1);
    CHECK_EQ_I64(test, totals->cents[LEDGER_SHARED_IN][LEDGER_SHARED_KIND_OPENING][LEDGER_SHARED_CATEGORY_OPERATIONS], 100000);
    CHECK_EQ_I64(test, totals->cents[LEDGER_SHARED_IN][LEDGER_SHARED_KIND_INCOME][LEDGER_SHARED_CATEGORY_OPERATIONS], 82230);
    CHECK_EQ_U64(test, totals->entries[LEDGER_SHARED_IN][LEDGER_SHARED_KIND_INCOME][LEDGER_SHARED_CATEGORY_OPERATIONS], 2);
    CHECK_EQ_I64(test, totals->cents[LEDGER_SHARED_OUT][LEDGER_SHARED_KIND_EXPENSE][LEDGER_SHARED_CATEGORY_SUPPLIES], 1850);
    CHECK_EQ_I64(test, totals->cents[LEDGER_SHARED_OUT][LEDGER_SHARED_KIND_EXPENSE][LEDGER_SHARED_CATEGORY_OPERATIONS], 15000);
    CHECK_EQ_U64(test, totals->entries[LEDGER_SHARED_OUT][LEDGER_SHARED_KIND_EXPENSE][LEDGER_SHARED_CATEGORY_OPERATIONS], 2);
    CHECK_EQ_I64(test, totals->cents[LEDGER_SHARED_OUT][LEDGER_SHARED_KIND_CORRECTION][LEDGER_SHARED_CATEGORY_COUNT_RECONCILIATION], 450);
    CHECK_EQ_I64(test, totals->cents[LEDGER_SHARED_IN][LEDGER_SHARED_KIND_TRANSFER][LEDGER_SHARED_CATEGORY_OWNER_TRANSFER], 0);
}

static void t_totals_of_one_night_open_with_the_balance_before_it(ctest_t *test) {
    CHECK(test, seed());
    CHECK(test, money_ledger_shared_totals_of(&book, NIGHT + 1, NIGHT + 1, &totals_held));
    CHECK_EQ_I64(test, totals_held.opening_cents, 129650);
    CHECK_EQ_I64(test, totals_held.closing_cents, 164930);
    CHECK_EQ_I64(test, totals_held.from_night, NIGHT + 1);
    CHECK_EQ_I64(test, totals_held.to_night, NIGHT + 1);
    CHECK(test, !money_ledger_shared_totals_of(&book, NIGHT + 1, NIGHT, &totals_held));
    CHECK(test, !money_ledger_shared_totals_of(NULL, NIGHT, NIGHT, &totals_held));
    CHECK(test, !money_ledger_shared_totals_of(&book, NIGHT, NIGHT, NULL));
}

static void t_till_cash_and_till_entry_skip_voided_takings(ctest_t *test) {
    CHECK(test, seed());
    CHECK_EQ_I64(test, money_ledger_shared_till_cash(&book, NIGHT), 39500);
    CHECK_EQ_U64(test, money_ledger_shared_till_entry(&book, NIGHT), 2);
    CHECK_EQ_I64(test, money_ledger_shared_till_cash(&book, NIGHT + 1), 42730);
    CHECK_EQ_U64(test, money_ledger_shared_till_entry(&book, NIGHT + 1), 7);
    CHECK_EQ_U64(test, money_ledger_shared_till_entry(&book, NIGHT + 2), 0);
    CHECK_EQ_U64(test, ledger_scene_void_flagged(&book, 7, "wrong", LEDGER_SHARED_FLAG_BEFORE_COUNT), 2);
    CHECK_EQ_I64(test, money_ledger_shared_till_cash(&book, NIGHT + 1), 0);
    CHECK_EQ_U64(test, money_ledger_shared_till_entry(&book, NIGHT + 1), 0);
    CHECK_EQ_I64(test, money_ledger_shared_till_cash(NULL, NIGHT), 0);
    CHECK_EQ_U64(test, money_ledger_shared_till_entry(NULL, NIGHT), 0);
}

CTEST_SUITE("ledger_select",
    {"lines_come_in_ledger_order_with_the_balance_after_each",
     t_lines_come_in_ledger_order_with_the_balance_after_each},
    {"lines_page_with_skip_cap_and_matched", t_lines_page_with_skip_cap_and_matched},
    {"filters_select_entries_and_leave_out_counts", t_filters_select_entries_and_leave_out_counts},
    {"bad_line_arguments_give_nothing", t_bad_line_arguments_give_nothing},
    {"record_selectors_refuse_bad_input", t_record_selectors_refuse_bad_input},
    {"link_selectors_refuse_bad_input", t_link_selectors_refuse_bad_input},
    {"text_selectors_refuse_bad_input", t_text_selectors_refuse_bad_input},
    {"balance_after_a_night_counts_live_entries_up_to_it", t_balance_after_a_night_counts_live_entries_up_to_it},
    {"count_views_give_the_previous_count_and_the_figures_since",
     t_count_views_give_the_previous_count_and_the_figures_since},
    {"last_count_and_counts_between_page_in_order", t_last_count_and_counts_between_page_in_order},
    {"counts_between_refuses_missing_arguments", t_counts_between_refuses_missing_arguments},
    {"totals_sum_live_entries_per_cell", t_totals_sum_live_entries_per_cell},
    {"totals_of_one_night_open_with_the_balance_before_it", t_totals_of_one_night_open_with_the_balance_before_it},
    {"till_cash_and_till_entry_skip_voided_takings", t_till_cash_and_till_entry_skip_voided_takings})
