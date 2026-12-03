#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_ledger_shared/tests/ledger_scene.h"

enum { NIGHT = SCENE_NIGHT };

static money_ledger_shared_ledger book;
static money_ledger_shared_ledger twin;

static void deliver(const ledger_scene_fact *fact) {
    ledger_scene_deliver(&book, SCENE_TIME_US, fact);
}

static void t_an_added_entry_is_appended_and_applied_twice_equals_once(ctest_t *test) {
    ledger_scene_entry given = ledger_scene_given(LEDGER_SHARED_IN, 1000, NIGHT);
    ledger_scene_reset(&book);
    deliver(ledger_scene_entry_fact(1, &given));
    memcpy(&twin, &book, sizeof twin);
    deliver(ledger_scene_entry_fact(1, &given));
    CHECK_EQ_U64(test, book.n_entries, 1);
    CHECK_EQ_U64(test, book.n_rejected, 0);
    CHECK_EQ_MEM(test, &book, sizeof twin, &twin, sizeof twin);
}

static void t_an_entry_id_gap_or_a_malformed_entry_is_counted_not_applied(ctest_t *test) {
    ledger_scene_entry given = ledger_scene_given(LEDGER_SHARED_IN, 1000, NIGHT);
    ledger_scene_reset(&book);
    deliver(ledger_scene_entry_fact(3, &given));
    given.night = LEDGER_SHARED_NIGHT_MIN - 1;
    deliver(ledger_scene_entry_fact(1, &given));
    given.night = LEDGER_SHARED_NIGHT_MAX + 1;
    deliver(ledger_scene_entry_fact(1, &given));
    given = ledger_scene_given(LEDGER_SHARED_IN, -1, NIGHT);
    deliver(ledger_scene_entry_fact(1, &given));
    given.amount_cents = LEDGER_SHARED_ENTRY_MAX_CENTS + 1;
    deliver(ledger_scene_entry_fact(1, &given));
    given = ledger_scene_given(LEDGER_SHARED_OUT, 1000, NIGHT);
    given.till = LEDGER_SHARED_TILL_BAR;
    deliver(ledger_scene_entry_fact(1, &given));
    CHECK_EQ_U64(test, book.n_entries, 0);
    CHECK_EQ_U64(test, book.n_rejected, 6);
    CHECK_EQ_U64(test, book.pool_used, 0);
}

static void t_an_entry_into_a_full_table_is_counted_not_applied(ctest_t *test) {
    ledger_scene_entry given = ledger_scene_given(LEDGER_SHARED_IN, 10, NIGHT);
    ledger_scene_reset(&book);
    book.n_entries = LEDGER_SHARED_ENTRIES_CAP;
    deliver(ledger_scene_entry_fact(LEDGER_SHARED_ENTRIES_CAP + 1u, &given));
    CHECK_EQ_U64(test, book.n_entries, LEDGER_SHARED_ENTRIES_CAP);
    CHECK_EQ_U64(test, book.n_rejected, 1);
    book.n_entries = LEDGER_SHARED_ENTRIES_CAP - 1u;
    deliver(ledger_scene_entry_fact(LEDGER_SHARED_ENTRIES_CAP, &given));
    CHECK_EQ_U64(test, book.n_entries, LEDGER_SHARED_ENTRIES_CAP);
    CHECK_EQ_U64(test, book.n_rejected, 1);
}

static void t_a_void_marks_its_entry_and_applied_twice_equals_once(ctest_t *test) {
    ledger_scene_entry given = ledger_scene_given(LEDGER_SHARED_OUT, 700, NIGHT);
    ledger_scene_reset(&book);
    CHECK_EQ_U64(test, ledger_scene_add(&book, &given), 1);
    deliver(ledger_scene_void_fact(1, 1, "typo"));
    memcpy(&twin, &book, sizeof twin);
    deliver(ledger_scene_void_fact(1, 1, "typo"));
    CHECK_EQ_U64(test, book.n_voids, 1);
    CHECK(test, (book.entries[0].flags & LEDGER_SHARED_FLAG_VOIDED) != 0);
    CHECK_EQ_I64(test, money_ledger_shared_balance(&book), 0);
    CHECK_EQ_MEM(test, &book, sizeof twin, &twin, sizeof twin);
}

static void t_a_void_with_a_gap_or_for_a_bad_entry_is_counted(ctest_t *test) {
    ledger_scene_entry given = ledger_scene_given(LEDGER_SHARED_OUT, 700, NIGHT);
    ledger_scene_reset(&book);
    CHECK_EQ_U64(test, ledger_scene_add(&book, &given), 1);
    deliver(ledger_scene_void_fact(2, 1, "gap"));
    deliver(ledger_scene_void_fact(1, 0, "zero"));
    deliver(ledger_scene_void_fact(1, 2, "unknown"));
    CHECK_EQ_U64(test, book.n_voids, 0);
    CHECK_EQ_U64(test, book.n_rejected, 3);
    CHECK_EQ_U64(test, ledger_scene_void(&book, 1, "first"), 1);
    deliver(ledger_scene_void_fact(2, 1, "again"));
    CHECK_EQ_U64(test, book.n_voids, 1);
    CHECK_EQ_U64(test, book.n_rejected, 4);
}

static void t_a_replacement_sets_replaced_by_once(ctest_t *test) {
    ledger_scene_entry given = ledger_scene_given(LEDGER_SHARED_OUT, 700, NIGHT);
    ledger_scene_reset(&book);
    CHECK_EQ_U64(test, ledger_scene_add(&book, &given), 1);
    CHECK_EQ_U64(test, ledger_scene_void(&book, 1, "typo"), 1);
    given.replaces = 1;
    CHECK_EQ_U64(test, ledger_scene_add(&book, &given), 2);
    CHECK_EQ_U64(test, ledger_scene_add(&book, &given), 3);
    CHECK_EQ_U64(test, book.voids[0].replaced_by, 2);
    CHECK_EQ_U64(test, money_ledger_shared_replaced_entry(&book, 2), 1);
    CHECK_EQ_U64(test, money_ledger_shared_replaced_entry(&book, 3), 0);
}

static void t_a_count_is_appended_and_applied_twice_equals_once(ctest_t *test) {
    ledger_scene_count given = ledger_scene_count_given(NIGHT, 5000);
    ledger_scene_reset(&book);
    deliver(ledger_scene_count_fact(1, &given));
    memcpy(&twin, &book, sizeof twin);
    deliver(ledger_scene_count_fact(1, &given));
    CHECK_EQ_U64(test, book.n_counts, 1);
    CHECK_EQ_MEM(test, &book, sizeof twin, &twin, sizeof twin);
    deliver(ledger_scene_count_fact(3, &given));
    given.counted_cents = -1;
    deliver(ledger_scene_count_fact(2, &given));
    given.counted_cents = LEDGER_SHARED_COUNT_MAX_CENTS + 1;
    deliver(ledger_scene_count_fact(2, &given));
    given.counted_cents = 10;
    given.night = LEDGER_SHARED_NIGHT_MAX + 1;
    deliver(ledger_scene_count_fact(2, &given));
    CHECK_EQ_U64(test, book.n_counts, 1);
    CHECK_EQ_U64(test, book.n_rejected, 4);
}

static void t_the_night_range_is_closed_at_both_ends(ctest_t *test) {
    ledger_scene_count counted = ledger_scene_count_given(LEDGER_SHARED_NIGHT_MIN, 10);
    ledger_scene_reset(&book);
    CHECK_EQ_U64(test, ledger_scene_cash(&book, LEDGER_SHARED_IN, 10, LEDGER_SHARED_NIGHT_MIN), 1);
    CHECK_EQ_U64(test, ledger_scene_cash(&book, LEDGER_SHARED_IN, 10, LEDGER_SHARED_NIGHT_MAX), 2);
    CHECK_EQ_U64(test, ledger_scene_record(&book, &counted), 1);
    counted.night = LEDGER_SHARED_NIGHT_MAX;
    CHECK_EQ_U64(test, ledger_scene_record(&book, &counted), 2);
    CHECK_EQ_U64(test, ledger_scene_cash(&book, LEDGER_SHARED_IN, 10, LEDGER_SHARED_NIGHT_MAX + 1), 0);
    counted.night = LEDGER_SHARED_NIGHT_MAX + 1;
    CHECK_EQ_U64(test, ledger_scene_record(&book, &counted), 0);
    CHECK_EQ_U64(test, book.n_rejected, 2);
}

static void t_a_rejection_is_counted_and_the_counter_saturates(ctest_t *test) {
    ledger_scene_reset(&book);
    deliver(ledger_scene_rejected_fact());
    deliver(ledger_scene_rejected_fact());
    CHECK_EQ_U64(test, book.n_rejected, 2);
    book.n_rejected = UINT32_MAX - 1u;
    deliver(ledger_scene_rejected_fact());
    deliver(ledger_scene_rejected_fact());
    deliver(ledger_scene_rejected_fact());
    CHECK_EQ_U64(test, book.n_rejected, UINT32_MAX);
}

static void t_the_voided_flag_of_an_entry_fact_is_never_stored(ctest_t *test) {
    ledger_scene_entry given = ledger_scene_given(LEDGER_SHARED_IN, 1000, NIGHT);
    ledger_scene_reset(&book);
    given.flags = LEDGER_SHARED_FLAG_VOIDED | LEDGER_SHARED_FLAG_PROVISIONAL;
    CHECK_EQ_U64(test, ledger_scene_add(&book, &given), 1);
    CHECK_EQ_U64(test, book.entries[0].flags, LEDGER_SHARED_FLAG_PROVISIONAL);
    CHECK_EQ_I64(test, money_ledger_shared_balance(&book), 1000);
}

CTEST_SUITE("ledger_direct",
    {"an_added_entry_is_appended_and_applied_twice_equals_once",
     t_an_added_entry_is_appended_and_applied_twice_equals_once},
    {"an_entry_id_gap_or_a_malformed_entry_is_counted_not_applied",
     t_an_entry_id_gap_or_a_malformed_entry_is_counted_not_applied},
    {"an_entry_into_a_full_table_is_counted_not_applied", t_an_entry_into_a_full_table_is_counted_not_applied},
    {"a_void_marks_its_entry_and_applied_twice_equals_once", t_a_void_marks_its_entry_and_applied_twice_equals_once},
    {"a_void_with_a_gap_or_for_a_bad_entry_is_counted", t_a_void_with_a_gap_or_for_a_bad_entry_is_counted},
    {"a_replacement_sets_replaced_by_once", t_a_replacement_sets_replaced_by_once},
    {"a_count_is_appended_and_applied_twice_equals_once", t_a_count_is_appended_and_applied_twice_equals_once},
    {"the_night_range_is_closed_at_both_ends", t_the_night_range_is_closed_at_both_ends},
    {"a_rejection_is_counted_and_the_counter_saturates", t_a_rejection_is_counted_and_the_counter_saturates},
    {"the_voided_flag_of_an_entry_fact_is_never_stored", t_the_voided_flag_of_an_entry_fact_is_never_stored})
