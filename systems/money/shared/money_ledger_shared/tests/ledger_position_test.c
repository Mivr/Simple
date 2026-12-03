#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_ledger_shared/tests/ledger_scene.h"

enum { NIGHT = SCENE_NIGHT };

static money_ledger_shared_ledger book;
static money_ledger_shared_ledger twin;

static uint32_t add_flagged(money_ledger_shared_ledger *ledger, uint8_t direction, int32_t amount_cents, int32_t night) {
    ledger_scene_entry given = ledger_scene_given(direction, amount_cents, night);
    given.flags = LEDGER_SHARED_FLAG_BEFORE_COUNT;
    return ledger_scene_add(ledger, &given);
}

static int64_t difference_of(uint32_t count) {
    money_ledger_shared_count_view view;
    if (!money_ledger_shared_count_view_of(&book, count, &view)) return INT64_MIN;
    return view.difference_cents;
}

static void t_entries_go_to_the_end_of_their_night(ctest_t *test) {
    ledger_scene_reset(&book);
    CHECK_EQ_U64(test, ledger_scene_cash(&book, LEDGER_SHARED_IN, 1000, NIGHT), 1);
    CHECK_EQ_U64(test, ledger_scene_cash(&book, LEDGER_SHARED_IN, 2000, NIGHT + 1), 2);
    CHECK_EQ_U64(test, ledger_scene_cash(&book, LEDGER_SHARED_OUT, 300, NIGHT), 3);
    CHECK_EQ_U64(test, ledger_scene_cash(&book, LEDGER_SHARED_OUT, 400, NIGHT - 1), 4);
    CHECK_EQ_STR(test, ledger_scene_order(&book), "e4 e1 e3 e2");
    CHECK_EQ_I64(test, money_ledger_shared_last_night(&book), NIGHT + 1);
}

static void t_a_flagged_entry_before_a_later_count_changes_the_difference(ctest_t *test) {
    ledger_scene_reset(&book);
    CHECK_EQ_U64(test, ledger_scene_cash(&book, LEDGER_SHARED_IN, 10000, NIGHT), 1);
    CHECK_EQ_U64(test, ledger_scene_record_cash(&book, NIGHT + 1, 9400, false), 1);
    CHECK_EQ_I64(test, difference_of(1), -600);
    CHECK_EQ_U64(test, add_flagged(&book, LEDGER_SHARED_OUT, 600, NIGHT), 2);
    CHECK_EQ_STR(test, ledger_scene_order(&book), "e1 e2 c1");
    CHECK_EQ_I64(test, difference_of(1), 0);
    CHECK_EQ_I64(test, money_ledger_shared_count_of(&book, 1)->book_cents, 10000);
}

static void t_the_flag_on_a_counted_night_goes_before_its_first_count(ctest_t *test) {
    ledger_scene_reset(&book);
    CHECK_EQ_U64(test, ledger_scene_cash(&book, LEDGER_SHARED_IN, 10000, NIGHT), 1);
    CHECK_EQ_U64(test, ledger_scene_record_cash(&book, NIGHT, 9550, true), 1);
    CHECK_EQ_U64(test, money_ledger_shared_count_of(&book, 1)->correction_entry, 2);
    CHECK_EQ_U64(test, ledger_scene_record_cash(&book, NIGHT, 9550, false), 2);
    CHECK_EQ_U64(test, add_flagged(&book, LEDGER_SHARED_OUT, 450, NIGHT), 3);
    CHECK_EQ_STR(test, ledger_scene_order(&book), "e1 e3 c1 e2 c2");
    CHECK_EQ_I64(test, difference_of(1), 0);
    CHECK_EQ_I64(test, difference_of(2), 450);
    CHECK_EQ_I64(test, money_ledger_shared_balance(&book), 9100);
}

static void t_an_unflagged_entry_of_a_counted_night_goes_after_its_counts(ctest_t *test) {
    ledger_scene_reset(&book);
    CHECK_EQ_U64(test, ledger_scene_cash(&book, LEDGER_SHARED_IN, 10000, NIGHT), 1);
    CHECK_EQ_U64(test, ledger_scene_record_cash(&book, NIGHT, 9550, true), 1);
    CHECK_EQ_U64(test, ledger_scene_cash(&book, LEDGER_SHARED_OUT, 450, NIGHT), 3);
    CHECK_EQ_STR(test, ledger_scene_order(&book), "e1 c1 e2 e3");
    CHECK_EQ_I64(test, difference_of(1), -450);
}

static void t_the_flag_on_a_night_without_counts_changes_nothing(ctest_t *test) {
    ledger_scene_reset(&book);
    ledger_scene_reset(&twin);
    CHECK_EQ_U64(test, ledger_scene_cash(&book, LEDGER_SHARED_IN, 1000, NIGHT), 1);
    CHECK_EQ_U64(test, ledger_scene_cash(&book, LEDGER_SHARED_IN, 1000, NIGHT + 1), 2);
    CHECK_EQ_U64(test, ledger_scene_cash(&twin, LEDGER_SHARED_IN, 1000, NIGHT), 1);
    CHECK_EQ_U64(test, ledger_scene_cash(&twin, LEDGER_SHARED_IN, 1000, NIGHT + 1), 2);
    CHECK_EQ_U64(test, add_flagged(&book, LEDGER_SHARED_OUT, 200, NIGHT), 3);
    CHECK_EQ_U64(test, ledger_scene_cash(&twin, LEDGER_SHARED_OUT, 200, NIGHT), 3);
    CHECK_EQ_STR(test, ledger_scene_order(&book), "e1 e3 e2");
    CHECK_EQ_MEM(test, book.order, sizeof book.order, twin.order, sizeof twin.order);
    CHECK_EQ_U64(test, ledger_scene_record_cash(&book, NIGHT + 3, 1800, false), 1);
    CHECK_EQ_U64(test, add_flagged(&book, LEDGER_SHARED_OUT, 100, NIGHT + 2), 4);
    CHECK_EQ_STR(test, ledger_scene_order(&book), "e1 e3 e2 e4 c1");
}

static void t_a_count_of_an_earlier_night_goes_before_the_later_lines(ctest_t *test) {
    ledger_scene_reset(&book);
    CHECK_EQ_U64(test, ledger_scene_cash(&book, LEDGER_SHARED_IN, 1000, NIGHT), 1);
    CHECK_EQ_U64(test, ledger_scene_cash(&book, LEDGER_SHARED_IN, 1000, NIGHT + 2), 2);
    CHECK_EQ_U64(test, ledger_scene_record_cash(&book, NIGHT + 1, 1000, false), 1);
    CHECK_EQ_STR(test, ledger_scene_order(&book), "e1 c1 e2");
    CHECK_EQ_U64(test, ledger_scene_record_cash(&book, NIGHT + 2, 2000, false), 2);
    CHECK_EQ_U64(test, ledger_scene_record_cash(&book, NIGHT + 3, 2000, false), 3);
    CHECK_EQ_STR(test, ledger_scene_order(&book), "e1 c1 e2 c2 c3");
}

static void t_two_counts_on_one_night_each_with_its_correction_right_after(ctest_t *test) {
    ledger_scene_reset(&book);
    CHECK_EQ_U64(test, ledger_scene_cash(&book, LEDGER_SHARED_IN, 5000, NIGHT), 1);
    CHECK_EQ_U64(test, ledger_scene_record_cash(&book, NIGHT, 4800, true), 1);
    CHECK_EQ_U64(test, ledger_scene_cash(&book, LEDGER_SHARED_OUT, 300, NIGHT), 3);
    CHECK_EQ_U64(test, ledger_scene_record_cash(&book, NIGHT, 4600, true), 2);
    CHECK_EQ_STR(test, ledger_scene_order(&book), "e1 c1 e2 e3 c2 e4");
    CHECK_EQ_U64(test, money_ledger_shared_count_of(&book, 2)->correction_entry, 4);
    CHECK_EQ_U64(test, money_ledger_shared_entry(&book, 4)->direction, LEDGER_SHARED_IN);
    CHECK_EQ_I64(test, money_ledger_shared_entry(&book, 4)->amount_cents, 100);
    CHECK_EQ_I64(test, money_ledger_shared_balance(&book), 4600);
}

static void t_a_void_changes_the_derived_difference_of_a_later_count(ctest_t *test) {
    ledger_scene_reset(&book);
    CHECK_EQ_U64(test, ledger_scene_cash(&book, LEDGER_SHARED_IN, 5000, NIGHT), 1);
    CHECK_EQ_U64(test, ledger_scene_cash(&book, LEDGER_SHARED_OUT, 700, NIGHT), 2);
    CHECK_EQ_U64(test, ledger_scene_record_cash(&book, NIGHT, 5000, true), 1);
    CHECK_EQ_U64(test, ledger_scene_void(&book, 3, "wrong"), 1);
    CHECK_EQ_I64(test, difference_of(1), 700);
    CHECK_EQ_U64(test, ledger_scene_void_flagged(&book, 2, "wrong", LEDGER_SHARED_FLAG_BEFORE_COUNT), 2);
    CHECK_EQ_I64(test, difference_of(1), 0);
    CHECK_EQ_I64(test, money_ledger_shared_balance(&book), 5000);
    CHECK_EQ_U64(test, money_ledger_shared_void_of(&book, 2)->flags, LEDGER_SHARED_FLAG_BEFORE_COUNT);
}

static void t_a_correction_goes_right_after_its_count_before_a_later_entry(ctest_t *test) {
    ledger_scene_count counted = ledger_scene_count_given(NIGHT, 900);
    ledger_scene_entry fix = ledger_scene_typed(LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_CORRECTION,
                                                LEDGER_SHARED_CATEGORY_COUNT_RECONCILIATION, 100);
    ledger_scene_reset(&book);
    CHECK_EQ_U64(test, ledger_scene_cash(&book, LEDGER_SHARED_IN, 1000, NIGHT), 1);
    counted.correction_entry = 3;
    CHECK_EQ_U64(test, ledger_scene_record(&book, &counted), 1);
    CHECK_EQ_U64(test, ledger_scene_cash(&book, LEDGER_SHARED_IN, 50, NIGHT), 2);
    fix.flags = LEDGER_SHARED_FLAG_FROM_COUNT;
    CHECK_EQ_U64(test, ledger_scene_add(&book, &fix), 3);
    CHECK_EQ_STR(test, ledger_scene_order(&book), "e1 c1 e3 e2");
}

static void t_a_backdated_entry_moves_the_difference_not_the_stored_book(ctest_t *test) {
    ledger_scene_reset(&book);
    CHECK_EQ_U64(test, ledger_scene_cash(&book, LEDGER_SHARED_IN, 20000, NIGHT), 1);
    CHECK_EQ_U64(test, ledger_scene_record_cash(&book, NIGHT + 1, 19000, true), 1);
    CHECK_EQ_U64(test, add_flagged(&book, LEDGER_SHARED_OUT, 1000, NIGHT + 1), 3);
    CHECK_EQ_STR(test, ledger_scene_order(&book), "e1 e3 c1 e2");
    CHECK_EQ_I64(test, money_ledger_shared_count_of(&book, 1)->book_cents, 20000);
    CHECK_EQ_I64(test, difference_of(1), 0);
    CHECK_EQ_I64(test, money_ledger_shared_balance(&book), 18000);
}

CTEST_SUITE("ledger_position",
    {"entries_go_to_the_end_of_their_night", t_entries_go_to_the_end_of_their_night},
    {"a_flagged_entry_before_a_later_count_changes_the_difference",
     t_a_flagged_entry_before_a_later_count_changes_the_difference},
    {"the_flag_on_a_counted_night_goes_before_its_first_count",
     t_the_flag_on_a_counted_night_goes_before_its_first_count},
    {"an_unflagged_entry_of_a_counted_night_goes_after_its_counts",
     t_an_unflagged_entry_of_a_counted_night_goes_after_its_counts},
    {"the_flag_on_a_night_without_counts_changes_nothing", t_the_flag_on_a_night_without_counts_changes_nothing},
    {"a_count_of_an_earlier_night_goes_before_the_later_lines", t_a_count_of_an_earlier_night_goes_before_the_later_lines},
    {"two_counts_on_one_night_each_with_its_correction_right_after",
     t_two_counts_on_one_night_each_with_its_correction_right_after},
    {"a_void_changes_the_derived_difference_of_a_later_count", t_a_void_changes_the_derived_difference_of_a_later_count},
    {"a_correction_goes_right_after_its_count_before_a_later_entry",
     t_a_correction_goes_right_after_its_count_before_a_later_entry},
    {"a_backdated_entry_moves_the_difference_not_the_stored_book",
     t_a_backdated_entry_moves_the_difference_not_the_stored_book})
