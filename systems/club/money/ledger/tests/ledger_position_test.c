#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/ledger/tests/lgfx.h"

enum { NIGHT = LGFX_NIGHT };

static lgfx_store_t g_store, g_twin;

static uint32_t add_flagged(lgfx_store_t *store, uint8_t direction, int32_t amount_cents, int32_t night) {
    ledger_entry_t entry = lgfx_entry(direction, amount_cents, night);
    entry.flags = LEDGER_FLAG_BEFORE_COUNT;
    entry.recorded_utc = lgfx_time(NIGHT + 5);
    return lgfx_add(store, &entry);
}

static uint32_t add_later(lgfx_store_t *store, uint8_t direction, int32_t amount_cents, int32_t night) {
    ledger_entry_t entry = lgfx_entry(direction, amount_cents, night);
    entry.recorded_utc = lgfx_time(NIGHT + 5);
    return lgfx_add(store, &entry);
}

static int64_t difference_of(uint32_t count) {
    ledger_count_view_t view;
    if (!ledger_count_view(&g_store.ledger, count, &view)) return INT64_MIN;
    return view.difference_cents;
}

static void t_entries_go_to_the_end_of_their_night(ctest_t *t) {
    lgfx_reset(&g_store);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_IN, 1000, NIGHT), 1);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_IN, 2000, NIGHT + 1), 2);
    CHECK_EQ_U64(t, add_later(&g_store, LEDGER_OUT, 300, NIGHT), 3);
    CHECK_EQ_U64(t, add_later(&g_store, LEDGER_OUT, 400, NIGHT - 1), 4);
    CHECK_EQ_STR(t, lgfx_order(&g_store.ledger), "e4 e1 e3 e2");
    CHECK_EQ_I64(t, ledger_last_night(&g_store.ledger), NIGHT + 1);
}

static void t_an_entry_before_a_later_count_needs_the_flag(ctest_t *t) {
    lgfx_reset(&g_store);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_IN, 10000, NIGHT), 1);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT + 1, 9400, false), 1);
    CHECK_EQ_I64(t, difference_of(1), -600);
    CHECK_EQ_U64(t, add_later(&g_store, LEDGER_OUT, 600, NIGHT), 0);
    CHECK_EQ_U64(t, lgfx_last_reason(), LEDGER_REJECT_BEFORE_COUNT);
    CHECK_EQ_U64(t, g_store.ledger.n_entries, 1);
    CHECK_EQ_U64(t, add_flagged(&g_store, LEDGER_OUT, 600, NIGHT), 2);
    CHECK_EQ_STR(t, lgfx_order(&g_store.ledger), "e1 e2 c1");
    CHECK_EQ_I64(t, difference_of(1), 0);
    CHECK_EQ_I64(t, ledger_count(&g_store.ledger, 1)->book_cents, 10000);
}

static void t_the_flag_on_a_counted_night_goes_before_its_first_count(ctest_t *t) {
    lgfx_reset(&g_store);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_IN, 10000, NIGHT), 1);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT, 9550, true), 1);
    CHECK_EQ_U64(t, ledger_count(&g_store.ledger, 1)->correction_entry, 2);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT, 9550, false), 2);
    CHECK_EQ_U64(t, add_flagged(&g_store, LEDGER_OUT, 450, NIGHT), 3);
    CHECK_EQ_STR(t, lgfx_order(&g_store.ledger), "e1 e3 c1 e2 c2");
    CHECK_EQ_I64(t, difference_of(1), 0);
    CHECK_EQ_I64(t, difference_of(2), 450);
    CHECK_EQ_I64(t, ledger_balance(&g_store.ledger), 9100);
}

static void t_an_unflagged_entry_of_a_counted_night_goes_after_its_counts(ctest_t *t) {
    lgfx_reset(&g_store);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_IN, 10000, NIGHT), 1);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT, 9550, true), 1);
    CHECK_EQ_U64(t, add_later(&g_store, LEDGER_OUT, 450, NIGHT), 3);
    CHECK_EQ_STR(t, lgfx_order(&g_store.ledger), "e1 c1 e2 e3");
    CHECK_EQ_I64(t, difference_of(1), -450);
}

static void t_the_flag_on_a_night_without_counts_changes_nothing(ctest_t *t) {
    lgfx_reset(&g_store);
    lgfx_reset(&g_twin);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_IN, 1000, NIGHT), 1);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_IN, 1000, NIGHT + 1), 2);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_twin, LEDGER_IN, 1000, NIGHT), 1);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_twin, LEDGER_IN, 1000, NIGHT + 1), 2);
    CHECK_EQ_U64(t, add_flagged(&g_store, LEDGER_OUT, 200, NIGHT), 3);
    CHECK_EQ_U64(t, add_later(&g_twin, LEDGER_OUT, 200, NIGHT), 3);
    CHECK_EQ_STR(t, lgfx_order(&g_store.ledger), "e1 e3 e2");
    CHECK_EQ_MEM(t, g_store.ledger.order, sizeof g_store.ledger.order, g_twin.ledger.order, sizeof g_twin.ledger.order);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT + 3, 1800, false), 1);
    CHECK_EQ_U64(t, add_flagged(&g_store, LEDGER_OUT, 100, NIGHT + 2), 4);
    CHECK_EQ_STR(t, lgfx_order(&g_store.ledger), "e1 e3 e2 e4 c1");
}

static void t_a_count_goes_at_the_end_and_not_before_a_later_line(ctest_t *t) {
    lgfx_reset(&g_store);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_IN, 1000, NIGHT), 1);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_IN, 1000, NIGHT + 2), 2);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT + 1, 1000, false), 0);
    CHECK_EQ_U64(t, lgfx_last_reason(), LEDGER_REJECT_COUNT_NOT_LAST);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT + 2, 2000, false), 1);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT + 3, 2000, false), 2);
    CHECK_EQ_STR(t, lgfx_order(&g_store.ledger), "e1 e2 c1 c2");
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT + 2, 2000, false), 0);
    CHECK_EQ_U64(t, lgfx_last_reason(), LEDGER_REJECT_COUNT_NOT_LAST);
}

static void t_two_counts_on_one_night_each_with_its_correction_right_after(ctest_t *t) {
    lgfx_reset(&g_store);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_IN, 5000, NIGHT), 1);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT, 4800, true), 1);
    CHECK_EQ_U64(t, add_later(&g_store, LEDGER_OUT, 300, NIGHT), 3);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT, 4600, true), 2);
    CHECK_EQ_STR(t, lgfx_order(&g_store.ledger), "e1 c1 e2 e3 c2 e4");
    CHECK_EQ_U64(t, ledger_count(&g_store.ledger, 2)->correction_entry, 4);
    CHECK_EQ_U64(t, ledger_entry(&g_store.ledger, 4)->direction, LEDGER_IN);
    CHECK_EQ_I64(t, ledger_entry(&g_store.ledger, 4)->amount_cents, 100);
    CHECK_EQ_I64(t, ledger_balance(&g_store.ledger), 4600);
}

static void t_a_void_before_a_count_needs_the_flag(ctest_t *t) {
    lgfx_reset(&g_store);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_IN, 5000, NIGHT), 1);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_OUT, 700, NIGHT), 2);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT, 5000, true), 1);
    CHECK_EQ_U64(t, lgfx_void(&g_store, 2, 0), 0);
    CHECK_EQ_U64(t, lgfx_last_reason(), LEDGER_REJECT_BEFORE_COUNT);
    CHECK_EQ_U64(t, lgfx_void(&g_store, 3, 0), 1);
    CHECK_EQ_I64(t, difference_of(1), 700);
    CHECK_EQ_U64(t, lgfx_void(&g_store, 2, LEDGER_FLAG_BEFORE_COUNT), 2);
    CHECK_EQ_I64(t, difference_of(1), 0);
    CHECK_EQ_I64(t, ledger_balance(&g_store.ledger), 5000);
    CHECK_EQ_U64(t, ledger_void(&g_store.ledger, 2)->flags, LEDGER_FLAG_BEFORE_COUNT);
}

static void t_a_backdated_entry_moves_the_difference_not_the_stored_book(ctest_t *t) {
    lgfx_reset(&g_store);
    CHECK_EQ_U64(t, lgfx_add_cash(&g_store, LEDGER_IN, 20000, NIGHT), 1);
    CHECK_EQ_U64(t, lgfx_record_cash(&g_store, NIGHT + 1, 19000, true), 1);
    CHECK_EQ_U64(t, add_flagged(&g_store, LEDGER_OUT, 1000, NIGHT + 1), 3);
    CHECK_EQ_STR(t, lgfx_order(&g_store.ledger), "e1 e3 c1 e2");
    CHECK_EQ_I64(t, ledger_count(&g_store.ledger, 1)->book_cents, 20000);
    CHECK_EQ_I64(t, difference_of(1), 0);
    CHECK_EQ_I64(t, ledger_balance(&g_store.ledger), 18000);
}

CTEST_SUITE("ledger_position",
    {"entries_go_to_the_end_of_their_night", t_entries_go_to_the_end_of_their_night},
    {"an_entry_before_a_later_count_needs_the_flag", t_an_entry_before_a_later_count_needs_the_flag},
    {"the_flag_on_a_counted_night_goes_before_its_first_count",
     t_the_flag_on_a_counted_night_goes_before_its_first_count},
    {"an_unflagged_entry_of_a_counted_night_goes_after_its_counts",
     t_an_unflagged_entry_of_a_counted_night_goes_after_its_counts},
    {"the_flag_on_a_night_without_counts_changes_nothing", t_the_flag_on_a_night_without_counts_changes_nothing},
    {"a_count_goes_at_the_end_and_not_before_a_later_line", t_a_count_goes_at_the_end_and_not_before_a_later_line},
    {"two_counts_on_one_night_each_with_its_correction_right_after",
     t_two_counts_on_one_night_each_with_its_correction_right_after},
    {"a_void_before_a_count_needs_the_flag", t_a_void_before_a_count_needs_the_flag},
    {"a_backdated_entry_moves_the_difference_not_the_stored_book",
     t_a_backdated_entry_moves_the_difference_not_the_stored_book})
