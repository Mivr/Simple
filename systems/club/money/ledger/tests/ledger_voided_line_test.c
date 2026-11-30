#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/ledger/tests/lgfx.h"

enum { NIGHT = LGFX_NIGHT };

static lgfx_store_t g_store;

static uint32_t add_flagged(int32_t night, int32_t amount_cents) {
    ledger_entry_t entry = lgfx_entry(LEDGER_OUT, amount_cents, night);
    entry.flags = LEDGER_FLAG_BEFORE_COUNT;
    return lgfx_add(&g_store, &entry);
}

static int64_t difference_of(uint32_t count) {
    ledger_count_view_t view;
    if (!ledger_count_view(&g_store.ledger, count, &view)) return INT64_MIN;
    return view.difference_cents;
}

static bool open_with_voided_later_entry(void) {
    lgfx_reset(&g_store);
    if (lgfx_add_cash(&g_store, LEDGER_IN, 52193, NIGHT) != 1) return false;
    if (lgfx_add_cash(&g_store, LEDGER_IN, 1, NIGHT + 7) != 2) return false;
    return lgfx_void(&g_store, 2, 0) == 1;
}

static void t_a_voided_entry_on_a_later_night_does_not_block_a_count(ctest_t *t) {
    CHECK(t, open_with_voided_later_entry());
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT + 1, 52193, true), 1);
    CHECK_EQ_U64(t, ledger_count(&g_store.ledger, 1)->book_cents, 52193);
    CHECK_EQ_U64(t, ledger_count(&g_store.ledger, 1)->correction_entry, 0);
    CHECK_EQ_STR(t, lgfx_order(&g_store.ledger), "e1 c1 e2");
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT + 6, 52000, false), 2);
    CHECK_EQ_STR(t, lgfx_order(&g_store.ledger), "e1 c1 c2 e2");
    CHECK_EQ_I64(t, difference_of(2), -193);
    CHECK_EQ_I64(t, ledger_balance(&g_store.ledger), 52193);
}

static void t_an_entry_not_voided_on_a_later_night_still_blocks_a_count(ctest_t *t) {
    CHECK(t, open_with_voided_later_entry());
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_OUT, 500, NIGHT + 3), 3);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT + 2, 0, false), 0);
    CHECK_EQ_U64(t, lgfx_last_reason(), LEDGER_REJECT_COUNT_NOT_LAST);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT + 3, 51693, true), 1);
    CHECK_EQ_STR(t, lgfx_order(&g_store.ledger), "e1 e3 c1 e2");
}

static void t_a_count_never_skips_an_earlier_count(ctest_t *t) {
    CHECK(t, open_with_voided_later_entry());
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT + 4, 52193, false), 1);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT + 3, 52193, false), 0);
    CHECK_EQ_U64(t, lgfx_last_reason(), LEDGER_REJECT_COUNT_NOT_LAST);
}

static void t_only_voided_entries_block_nothing(ctest_t *t) {
    lgfx_reset(&g_store);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_IN, 300, NIGHT + 5), 1);
    CHECK_EQ_U64(t, lgfx_void(&g_store, 1, 0), 1);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT, 0, true), 1);
    CHECK_EQ_STR(t, lgfx_order(&g_store.ledger), "c1 e1");
    CHECK_EQ_I64(t, ledger_last_night(&g_store.ledger), NIGHT + 5);
}

static void t_a_settled_count_books_its_correction_right_after_it(ctest_t *t) {
    const ledger_record_t *correction;
    CHECK(t, open_with_voided_later_entry());
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT + 1, 50000, true), 1);
    CHECK_EQ_U64(t, ledger_count(&g_store.ledger, 1)->correction_entry, 3);
    correction = ledger_entry(&g_store.ledger, 3);
    CHECK(t, correction != NULL);
    CHECK_EQ_I64(t, correction->amount_cents, 2193);
    CHECK_EQ_U64(t, correction->direction, LEDGER_OUT);
    CHECK_EQ_STR(t, lgfx_order(&g_store.ledger), "e1 c1 e3 e2");
    CHECK_EQ_I64(t, difference_of(1), -2193);
    CHECK_EQ_I64(t, ledger_balance(&g_store.ledger), 50000);
}

static void t_an_entry_before_such_a_count_still_needs_the_flag(ctest_t *t) {
    CHECK(t, open_with_voided_later_entry());
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT + 2, 52193, true), 1);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_OUT, 700, NIGHT + 1), 0);
    CHECK_EQ_U64(t, lgfx_last_reason(), LEDGER_REJECT_BEFORE_COUNT);
    CHECK_EQ_U64(t, add_flagged(NIGHT + 1, 700), 3);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_OUT, 800, NIGHT + 4), 4);
    CHECK_EQ_STR(t, lgfx_order(&g_store.ledger), "e1 e3 c1 e4 e2");
    CHECK_EQ_I64(t, difference_of(1), 700);
}

static void t_an_entry_voided_before_a_count_changes_its_derived_difference(ctest_t *t) {
    CHECK(t, open_with_voided_later_entry());
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_OUT, 1000, NIGHT + 1), 3);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT + 2, 51193, true), 1);
    CHECK_EQ_I64(t, difference_of(1), 0);
    CHECK_EQ_U64(t, lgfx_void(&g_store, 3, 0), 0);
    CHECK_EQ_U64(t, lgfx_last_reason(), LEDGER_REJECT_BEFORE_COUNT);
    CHECK_EQ_U64(t, lgfx_void(&g_store, 3, LEDGER_FLAG_BEFORE_COUNT), 2);
    CHECK_EQ_I64(t, difference_of(1), -1000);
    CHECK_EQ_I64(t, ledger_count(&g_store.ledger, 1)->book_cents, 51193);
    CHECK_EQ_I64(t, ledger_balance(&g_store.ledger), 52193);
}

static void t_a_voided_last_correction_needs_no_flag_and_keeps_its_count(ctest_t *t) {
    CHECK(t, open_with_voided_later_entry());
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT + 1, 52000, true), 1);
    CHECK_EQ_U64(t, lgfx_void(&g_store, 3, 0), 2);
    CHECK_EQ_I64(t, difference_of(1), -193);
    CHECK_EQ_I64(t, ledger_balance(&g_store.ledger), 52193);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT + 1, 52000, true), 2);
    CHECK_EQ_I64(t, difference_of(2), -193);
    CHECK_EQ_STR(t, lgfx_order(&g_store.ledger), "e1 c1 e3 c2 e4 e2");
}

CTEST_SUITE("ledger_voided_line",
    {"a_voided_entry_on_a_later_night_does_not_block_a_count",
     t_a_voided_entry_on_a_later_night_does_not_block_a_count},
    {"an_entry_not_voided_on_a_later_night_still_blocks_a_count",
     t_an_entry_not_voided_on_a_later_night_still_blocks_a_count},
    {"a_count_never_skips_an_earlier_count", t_a_count_never_skips_an_earlier_count},
    {"only_voided_entries_block_nothing", t_only_voided_entries_block_nothing},
    {"a_settled_count_books_its_correction_right_after_it", t_a_settled_count_books_its_correction_right_after_it},
    {"an_entry_before_such_a_count_still_needs_the_flag", t_an_entry_before_such_a_count_still_needs_the_flag},
    {"an_entry_voided_before_a_count_changes_its_derived_difference",
     t_an_entry_voided_before_a_count_changes_its_derived_difference},
    {"a_voided_last_correction_needs_no_flag_and_keeps_its_count",
     t_a_voided_last_correction_needs_no_flag_and_keeps_its_count})
