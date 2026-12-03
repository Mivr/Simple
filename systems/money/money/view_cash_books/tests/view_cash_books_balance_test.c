#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_cash_books/tests/view_cash_books_bench.h"

static money_answered_cash_books now_balance(void) {
    return books_answered(MONEY_TOOL_GET_CASH_BALANCE);
}

static money_answered_cash_books dated_balance(const char *date) {
    money_answered_cash_books answered = books_answered(MONEY_TOOL_GET_CASH_BALANCE);
    answered.night = books_day(date);
    answered.night_given = 1;
    return answered;
}

static void t_the_balance_now_names_the_last_count(ctest_t *test) {
    money_answered_cash_books answered = now_balance();
    CHECK(test, books_story(1));
    CHECK(test, books_says(&answered,
        "Book balance now: 1849.30 EUR; the last line is on night 2026-12-05.\n"
        "Last count: count 41 of 2026-12-05, counted 1849.30 EUR by Ana Petrova 2026-12-06 03:55; the book said 1853.80 "
        "before it; difference -4.50 EUR (within 10.00: till change). Booked as correction entry 407.\n"
        "Since then: in 0.00 EUR in 0 entries, out 0.00 EUR in 0 entries.\n"));
}

static void t_a_dated_balance_names_the_night_and_the_count_before_it(ctest_t *test) {
    money_answered_cash_books answered = dated_balance("2026-11-29");
    CHECK(test, books_story(1));
    CHECK(test, books_says(&answered,
        "Book balance after night 2026-11-29 (Sun): 1235.00 EUR.\n"
        "Last count: count 40 of 2026-11-29, counted 1235.00 EUR by Boris Kolev 2026-11-30 04:20; the book said 1216.00 "
        "before it; difference +19.00 EUR (10.00 to 50.00: recheck the payouts and storno receipts). Booked as correction "
        "entry 396.\n"
        "Since then: in 0.00 EUR in 0 entries, out 0.00 EUR in 0 entries.\n"));
}

static void t_the_cash_since_the_last_count_is_summed_without_voids(ctest_t *test) {
    money_answered_cash_books answered = now_balance();
    CHECK(test, books_story_month());
    CHECK(test, books_says(&answered,
        "Book balance now: 870.00 EUR; the last line is on night 2026-11-29.\n"
        "Last count: count 3 of 2026-11-28, counted 870.00 EUR by Ana Petrova 2026-11-30 23:00; the book said 880.00 "
        "before it; difference -10.00 EUR (within 10.00: till change). Not booked.\n"
        "Since then: in 0.00 EUR in 0 entries, out 10.00 EUR in 1 entry.\n"));
}

static void t_the_balance_of_an_imported_count_says_imported(ctest_t *test) {
    money_answered_cash_books answered = dated_balance("2026-09-03");
    CHECK(test, books_story_imported());
    CHECK(test, books_says(&answered,
        "Book balance after night 2026-09-03 (Thu): 807.00 EUR.\n"
        "Last count: count 1 of 2026-09-03, counted 807.00 EUR, imported; the book said 808.00 before it; difference "
        "-1.00 EUR (within 10.00: till change). Booked as correction entry 4.\n"
        "Since then: in 0.00 EUR in 0 entries, out 0.00 EUR in 0 entries.\n"));
}

static void t_a_date_before_every_line_has_no_count(ctest_t *test) {
    money_answered_cash_books answered = dated_balance("2026-08-31");
    CHECK(test, books_story_imported());
    CHECK(test, books_says(&answered, "Book balance after night 2026-08-31 (Mon): 0.00 EUR.\nLast count: none.\n"));
}

static void t_an_empty_ledger_says_so(ctest_t *test) {
    money_answered_cash_books answered = now_balance();
    CHECK(test, books_open());
    CHECK(test, books_says(&answered, "The cash ledger is empty: no entries and no counts.\n"));
    answered = dated_balance("2026-12-01");
    CHECK(test, books_says(&answered, "The cash ledger is empty: no entries and no counts.\n"));
}

static void t_a_voided_correction_entry_is_named_as_voided(ctest_t *test) {
    money_answered_cash_books answered = dated_balance("2026-11-22");
    CHECK(test, books_story_month());
    CHECK(test, books_void(21, "wrong", BOOKS_ANA, books_local("2026-11-30", 23, 5)));
    CHECK(test, strstr(books_text(&answered, &(bool){false}), "Booked as correction entry 21, since voided.\n") != NULL);
}

static void t_a_count_after_the_date_is_not_the_last_count(ctest_t *test) {
    money_answered_cash_books answered = dated_balance("2026-11-21");
    CHECK(test, books_story_month());
    CHECK(test, strstr(books_text(&answered, &(bool){false}), "Last count: count 1 of 2026-11-20, counted 534.30 EUR") != NULL);
}

static void t_the_nearly_full_warning_appears_under_a_tenth_free(ctest_t *test) {
    money_answered_cash_books answered = now_balance();
    const char *text;
    CHECK(test, books_story_imported());
    books_ledger()->pool_used = LEDGER_SHARED_TEXT_POOL - 100u;
    text = books_text(&answered, &(bool){false});
    CHECK(test, strstr(text, "Warning: the cash ledger is nearly full: room for 6140 more entries, 511 counts, 512 voids and "
                             "100 bytes of text.\n") != NULL);
    books_ledger()->pool_used = LEDGER_SHARED_TEXT_POOL / 2u;
    CHECK(test, strstr(books_text(&answered, &(bool){false}), "nearly full") == NULL);
}

static void t_a_nearly_full_void_table_warns_too(ctest_t *test) {
    money_answered_cash_books answered = now_balance();
    CHECK(test, books_story_imported());
    books_ledger()->n_voids = LEDGER_SHARED_VOIDS_CAP - 20u;
    CHECK(test, strstr(books_text(&answered, &(bool){false}), "511 counts, 20 voids and") != NULL);
}

CTEST_SUITE("view_cash_books_balance",
            {"the_balance_now_names_the_last_count", t_the_balance_now_names_the_last_count},
            {"a_dated_balance_names_the_night_and_the_count_before_it",
             t_a_dated_balance_names_the_night_and_the_count_before_it},
            {"the_cash_since_the_last_count_is_summed_without_voids",
             t_the_cash_since_the_last_count_is_summed_without_voids},
            {"the_balance_of_an_imported_count_says_imported", t_the_balance_of_an_imported_count_says_imported},
            {"a_date_before_every_line_has_no_count", t_a_date_before_every_line_has_no_count},
            {"an_empty_ledger_says_so", t_an_empty_ledger_says_so},
            {"a_voided_correction_entry_is_named_as_voided", t_a_voided_correction_entry_is_named_as_voided},
            {"a_count_after_the_date_is_not_the_last_count", t_a_count_after_the_date_is_not_the_last_count},
            {"the_nearly_full_warning_appears_under_a_tenth_free",
             t_the_nearly_full_warning_appears_under_a_tenth_free},
            {"a_nearly_full_void_table_warns_too", t_a_nearly_full_void_table_warns_too})
