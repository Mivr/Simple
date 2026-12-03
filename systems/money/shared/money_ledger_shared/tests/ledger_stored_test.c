#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_ledger_shared/tests/ledger_scene.h"

enum { NIGHT = SCENE_NIGHT, VIEWS = 8 };

static money_ledger_shared_ledger book;
static money_ledger_shared_ledger twin;
static money_ledger_shared_view views[VIEWS];
static money_ledger_shared_count_view count_views[VIEWS];
static money_ledger_shared_totals totals_held;

static void preset_counts(uint32_t entries, uint32_t counts, uint32_t voids) {
    ledger_scene_reset(&book);
    book.n_entries = entries;
    book.n_counts = counts;
    book.n_voids = voids;
}

static void t_stored_fold_outside_the_array_changes_nothing_in_a_full_state(ctest_t *test) {
    ledger_scene_entry given = ledger_scene_given(LEDGER_SHARED_IN, 100, NIGHT);
    ledger_scene_count counted = ledger_scene_count_given(NIGHT, 100);
    preset_counts(LEDGER_SHARED_ENTRIES_CAP, LEDGER_SHARED_COUNTS_CAP, LEDGER_SHARED_VOIDS_CAP);
    memcpy(&twin, &book, sizeof twin);
    ledger_scene_deliver(&book, SCENE_TIME_US, ledger_scene_entry_fact(LEDGER_SHARED_ENTRIES_CAP + 1u, &given));
    ledger_scene_deliver(&book, SCENE_TIME_US, ledger_scene_count_fact(LEDGER_SHARED_COUNTS_CAP + 1u, &counted));
    ledger_scene_deliver(&book, SCENE_TIME_US, ledger_scene_void_fact(LEDGER_SHARED_VOIDS_CAP + 1u, 1, "late"));
    twin.n_rejected = 3;
    CHECK_EQ_MEM(test, &book, sizeof twin, &twin, sizeof twin);
}

static void t_stored_counts_past_the_arrays_never_index_past_them(ctest_t *test) {
    money_ledger_shared_page page = {.skip = 0, .cap = VIEWS};
    money_ledger_shared_range range = {0, INT32_MAX};
    money_ledger_shared_filter filter = ledger_scene_everything();
    money_ledger_shared_space space;
    preset_counts(UINT32_MAX, UINT32_MAX, UINT32_MAX);
    filter.from_night = INT32_MIN;
    filter.to_night = INT32_MAX;
    for (uint32_t slot = 0; slot < LEDGER_SHARED_LINES_CAP; slot++) {
        book.order[slot] = (uint16_t)(LEDGER_SHARED_ORDER_COUNT_BASE + slot % LEDGER_SHARED_COUNTS_CAP);
    }
    CHECK(test, money_ledger_shared_entry(&book, UINT32_MAX) == NULL);
    CHECK(test, money_ledger_shared_entry(&book, LEDGER_SHARED_ENTRIES_CAP + 1u) == NULL);
    CHECK(test, money_ledger_shared_count_of(&book, LEDGER_SHARED_COUNTS_CAP + 1u) == NULL);
    CHECK(test, money_ledger_shared_void_of(&book, LEDGER_SHARED_ENTRIES_CAP + 1u) == NULL);
    CHECK_EQ_U64(test, money_ledger_shared_lines(&book, &filter, &page, views), VIEWS);
    CHECK_EQ_U64(test, page.matched, LEDGER_SHARED_LINES_CAP);
    CHECK(test, money_ledger_shared_totals_of(&book, INT32_MIN, INT32_MAX, &totals_held));
    CHECK_EQ_U64(test, money_ledger_shared_counts_between(&book, &range, &page, count_views), VIEWS);
    CHECK(test, money_ledger_shared_space_of(&book, &space));
    CHECK_EQ_U64(test, space.entries_free | space.counts_free | space.voids_free, 0);
}

static void t_a_stored_pool_count_past_the_pool_leaves_no_room_and_no_text(ctest_t *test) {
    ledger_scene_entry given = ledger_scene_given(LEDGER_SHARED_IN, 100, NIGHT);
    money_ledger_shared_space space;
    ledger_scene_reset(&book);
    book.pool_used = UINT32_MAX;
    CHECK(test, money_ledger_shared_space_of(&book, &space));
    CHECK_EQ_U64(test, space.text_free, 0);
    CHECK_EQ_U64(test, ledger_scene_add(&book, &given), 1);
    CHECK_EQ_U64(test, book.entry_text[0].state, LEDGER_SHARED_TEXT_NOT_HELD);
    CHECK_EQ_U64(test, book.pool_used, UINT32_MAX);
    CHECK_EQ_U64(test, money_ledger_shared_counterparty(&book, 1).len, 0);
}

static void t_a_stored_reference_past_the_pool_gives_no_text(ctest_t *test) {
    ledger_scene_entry given = ledger_scene_given(LEDGER_SHARED_IN, 100, NIGHT);
    ledger_scene_reset(&book);
    CHECK_EQ_U64(test, ledger_scene_add(&book, &given), 1);
    book.entry_text[0].offset = UINT32_MAX;
    CHECK_EQ_U64(test, money_ledger_shared_counterparty(&book, 1).len, 0);
    CHECK_EQ_U64(test, money_ledger_shared_note(&book, 1).len, 0);
    book.entry_text[0].offset = LEDGER_SHARED_TEXT_POOL;
    CHECK_EQ_U64(test, money_ledger_shared_counterparty(&book, 1).len, 0);
}

static void t_a_sum_of_stored_amounts_is_exact_at_the_largest_entries(ctest_t *test) {
    ledger_scene_entry given = ledger_scene_given(LEDGER_SHARED_IN, LEDGER_SHARED_ENTRY_MAX_CENTS, NIGHT);
    ledger_scene_reset(&book);
    for (uint32_t index = 0; index < LEDGER_SHARED_ENTRIES_CAP; index++) CHECK_EQ_U64(test, ledger_scene_add(&book, &given), index + 1u);
    CHECK_EQ_I64(test, money_ledger_shared_balance(&book), (int64_t)LEDGER_SHARED_ENTRY_MAX_CENTS * LEDGER_SHARED_ENTRIES_CAP);
    CHECK(test, money_ledger_shared_totals_of(&book, INT32_MIN, INT32_MAX, &totals_held));
    CHECK_EQ_I64(test, totals_held.in_cents, (int64_t)LEDGER_SHARED_ENTRY_MAX_CENTS * LEDGER_SHARED_ENTRIES_CAP);
    CHECK_EQ_I64(test, totals_held.opening_cents, 0);
}

static void t_extreme_fields_of_a_stored_fact_are_refused_not_summed(ctest_t *test) {
    ledger_scene_entry given = ledger_scene_given(LEDGER_SHARED_IN, INT32_MAX, NIGHT);
    ledger_scene_count counted = ledger_scene_count_given(NIGHT, INT32_MIN);
    ledger_scene_reset(&book);
    CHECK_EQ_U64(test, ledger_scene_add(&book, &given), 0);
    given.amount_cents = INT32_MIN;
    CHECK_EQ_U64(test, ledger_scene_add(&book, &given), 0);
    given.amount_cents = 1;
    given.night = INT32_MIN;
    CHECK_EQ_U64(test, ledger_scene_add(&book, &given), 0);
    given.night = INT32_MAX;
    CHECK_EQ_U64(test, ledger_scene_add(&book, &given), 0);
    CHECK_EQ_U64(test, ledger_scene_record(&book, &counted), 0);
    counted.counted_cents = INT32_MAX;
    CHECK_EQ_U64(test, ledger_scene_record(&book, &counted), 0);
    CHECK_EQ_U64(test, book.n_rejected, 6);
    CHECK_EQ_I64(test, money_ledger_shared_balance(&book), 0);
}

static void t_a_stored_book_value_and_extreme_head_times_are_kept_as_stored(ctest_t *test) {
    ledger_scene_count counted = ledger_scene_count_given(NIGHT, 100);
    ledger_scene_reset(&book);
    counted.book_cents = INT64_MIN;
    ledger_scene_deliver(&book, INT64_MAX, ledger_scene_count_fact(1, &counted));
    CHECK_EQ_I64(test, money_ledger_shared_count_of(&book, 1)->book_cents, INT64_MIN);
    CHECK_EQ_I64(test, money_ledger_shared_count_of(&book, 1)->counted_utc, INT64_MAX / 1000000);
    ledger_scene_deliver(&book, INT64_MIN + 1, ledger_scene_entry_fact(1, &(ledger_scene_entry){
        .direction = LEDGER_SHARED_IN, .kind = LEDGER_SHARED_KIND_INCOME, .category = LEDGER_SHARED_CATEGORY_OPERATIONS,
        .night = NIGHT, .amount_cents = 5}));
    CHECK_EQ_I64(test, money_ledger_shared_entry(&book, 1)->recorded_utc, (INT64_MIN + 1) / 1000000);
}

static void t_the_difference_of_a_count_is_exact_at_the_extreme_amounts(ctest_t *test) {
    ledger_scene_entry given = ledger_scene_given(LEDGER_SHARED_OUT, LEDGER_SHARED_ENTRY_MAX_CENTS, NIGHT);
    ledger_scene_count counted = ledger_scene_count_given(NIGHT + 1, LEDGER_SHARED_COUNT_MAX_CENTS);
    ledger_scene_reset(&book);
    for (uint32_t index = 0; index < 100; index++) CHECK_EQ_U64(test, ledger_scene_add(&book, &given), index + 1u);
    CHECK_EQ_U64(test, ledger_scene_record(&book, &counted), 1);
    CHECK(test, money_ledger_shared_count_view_of(&book, 1, &count_views[0]));
    CHECK_EQ_I64(test, count_views[0].book_cents, -(int64_t)LEDGER_SHARED_ENTRY_MAX_CENTS * 100);
    CHECK_EQ_I64(test, count_views[0].difference_cents, (int64_t)LEDGER_SHARED_COUNT_MAX_CENTS + (int64_t)LEDGER_SHARED_ENTRY_MAX_CENTS * 100);
}

CTEST_SUITE("ledger_stored",
    {"stored_fold_outside_the_array_changes_nothing_in_a_full_state",
     t_stored_fold_outside_the_array_changes_nothing_in_a_full_state},
    {"stored_counts_past_the_arrays_never_index_past_them", t_stored_counts_past_the_arrays_never_index_past_them},
    {"a_stored_pool_count_past_the_pool_leaves_no_room_and_no_text",
     t_a_stored_pool_count_past_the_pool_leaves_no_room_and_no_text},
    {"a_stored_reference_past_the_pool_gives_no_text", t_a_stored_reference_past_the_pool_gives_no_text},
    {"a_sum_of_stored_amounts_is_exact_at_the_largest_entries", t_a_sum_of_stored_amounts_is_exact_at_the_largest_entries},
    {"extreme_fields_of_a_stored_fact_are_refused_not_summed", t_extreme_fields_of_a_stored_fact_are_refused_not_summed},
    {"a_stored_book_value_and_extreme_head_times_are_kept_as_stored",
     t_a_stored_book_value_and_extreme_head_times_are_kept_as_stored},
    {"the_difference_of_a_count_is_exact_at_the_extreme_amounts",
     t_the_difference_of_a_count_is_exact_at_the_extreme_amounts})
