#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_cash_books/tests/view_cash_books_bench.h"

static void t_the_counts_list_shows_the_cash_since_the_count_before(ctest_t *test) {
    money_answered_cash_books answered = books_range(MONEY_TOOL_LIST_CASH_COUNTS, "2026-11-28", "2026-12-05");
    CHECK(test, books_story(1));
    CHECK(test, books_says(&answered,
        "2 counts from 2026-11-28 to 2026-12-05. Amounts in EUR.\n"
        "2026-11-29 count 40: counted 1235.00 = 1x100 + 15x50 + 16x20 + 6x10 + 1x5 | book 1216.00 | difference +19.00 "
        "(10.00 to 50.00: recheck the payouts and storno receipts) | by Boris Kolev 2026-11-30 04:20 | difference booked as "
        "entry 396 | since count 39: in 980.00, out 1102.00 in 9 entries\n"
        "2026-12-05 count 41: counted 1849.30 = 4x100 + 20x50 + 21x20 + 2x10 + 1x5 + coins 4.30 | book 1853.80 | "
        "difference -4.50 (within 10.00: till change) | by Ana Petrova 2026-12-06 03:55 | difference booked as entry 407 | "
        "note: coins in the bar drawer not counted | since count 40: in 1022.30, out 403.50 in 9 entries (1 voided)\n"));
}

static void t_the_counts_of_the_month_show_cash_since_the_count_before(ctest_t *test) {
    money_answered_cash_books answered = books_range(MONEY_TOOL_LIST_CASH_COUNTS, "2026-11-01", "2026-11-30");
    CHECK(test, books_story_month());
    CHECK(test, books_says(&answered,
        "3 counts from 2026-11-01 to 2026-11-30. Amounts in EUR.\n"
        "2026-11-20 count 1: counted 534.30 | book 534.30 | difference +0.00 (exact) | by Ana Petrova 2026-11-30 23:00 | "
        "since the start: in 1438.00, out 903.70 in 19 entries\n"
        "2026-11-22 count 2: counted 730.00 | book 734.30 | difference -4.30 (within 10.00: till change) | by Ana Petrova "
        "2026-11-30 23:00 | difference booked as entry 21 | since count 1: in 200.00, out 0.00 in 1 entry\n"
        "2026-11-28 count 3: counted 870.00 | book 880.00 | difference -10.00 (within 10.00: till change) | by Ana Petrova "
        "2026-11-30 23:00 | since count 2: in 150.00, out 0.00 in 1 entry (1 voided)\n"));
}

static void t_the_counts_list_shows_the_imported_count(ctest_t *test) {
    money_answered_cash_books answered = books_range(MONEY_TOOL_LIST_CASH_COUNTS, "2026-09-01", "2026-09-30");
    CHECK(test, books_story_imported());
    CHECK(test, books_says(&answered,
        "1 count from 2026-09-01 to 2026-09-30. Amounts in EUR.\n"
        "2026-09-03 count 1: counted 807.00 | book 808.00 | difference -1.00 (within 10.00: till change) | imported (row "
        "2026-09-03 #1) | difference booked as entry 4 | note: counted twice | since the start: in 820.00, out 12.00 in 3 "
        "entries\n"));
}

static void t_an_empty_range_of_counts_says_no_counts(ctest_t *test) {
    money_answered_cash_books answered = books_range(MONEY_TOOL_LIST_CASH_COUNTS, "2025-12-06", "2026-12-06");
    CHECK(test, books_open());
    CHECK(test, books_says(&answered, "No counts from 2025-12-06 to 2026-12-06.\n"));
}

static void t_the_default_counts_range_header_is_what_the_answer_names(ctest_t *test) {
    money_answered_cash_books answered = books_range(MONEY_TOOL_LIST_CASH_COUNTS, "2025-11-30", "2026-11-30");
    CHECK(test, books_story_month());
    CHECK_EQ_STR(test, books_line(books_text(&answered, &(bool){false}), 0), "3 counts from 2025-11-30 to 2026-11-30. Amounts in EUR.");
}

static uint32_t counted_with(int32_t counted_cents, int32_t book_cents) {
    books_entry entry = books_entry_of("2026-12-05", LEDGER_SHARED_IN, book_cents);
    books_count count = books_count_of("2026-12-05", counted_cents);
    count.flags = 0;
    if (!books_open() || books_add(&entry) != 1u) return 0;
    return books_record(&count);
}

static bool verdict_is(int32_t counted_cents, const char *words) {
    money_answered_cash_books answered = books_range(MONEY_TOOL_LIST_CASH_COUNTS, "2026-12-05", "2026-12-05");
    char expected[128];
    size_t length;
    if (counted_with(counted_cents, 10000) != 1u) return false;
    length = strlen(words);
    if (length + 2u > sizeof expected) return false;
    memcpy(expected, words, length);
    expected[length] = ')';
    expected[length + 1u] = 0;
    return strstr(books_text(&answered, &(bool){false}), expected) != NULL;
}

static void t_each_verdict_band_has_its_words(ctest_t *test) {
    CHECK(test, verdict_is(10000, "(exact"));
    CHECK(test, verdict_is(9000, "(within 10.00: till change"));
    CHECK(test, verdict_is(11000, "(within 10.00: till change"));
    CHECK(test, verdict_is(8999, "(10.00 to 50.00: recheck the payouts and storno receipts"));
    CHECK(test, verdict_is(15000, "(10.00 to 50.00: recheck the payouts and storno receipts"));
    CHECK(test, verdict_is(15001, "(over 50.00: a real gap, walk the cash path"));
    CHECK(test, verdict_is(4999, "(over 50.00: a real gap, walk the cash path"));
}

static void t_amounts_are_shown_with_two_decimals_and_signed_differences(ctest_t *test) {
    money_answered_cash_books answered = books_range(MONEY_TOOL_LIST_CASH_COUNTS, "2026-12-05", "2026-12-05");
    CHECK_EQ_U64(test, counted_with(100, 105), 1u);
    CHECK(test, strstr(books_text(&answered, &(bool){false}), "counted 1.00 | book 1.05 | difference -0.05 (within 10.00: till change)") != NULL);
    CHECK_EQ_U64(test, counted_with(106, 105), 1u);
    CHECK(test, strstr(books_text(&answered, &(bool){false}), "counted 1.06 | book 1.05 | difference +0.01 (within 10.00: till change)") != NULL);
}

static void t_a_count_without_pieces_or_coins_names_no_pieces(ctest_t *test) {
    money_answered_cash_books answered = books_range(MONEY_TOOL_LIST_CASH_COUNTS, "2026-12-05", "2026-12-05");
    books_count count = books_count_of("2026-12-05", 50);
    CHECK(test, books_open());
    count.flags = LEDGER_SHARED_COUNT_HAS_PIECES;
    count.coins_cents = 50;
    CHECK_EQ_U64(test, books_record(&count), 1u);
    CHECK(test, strstr(books_text(&answered, &(bool){false}), "counted 0.50 = coins 0.50 |") != NULL);
    books_ledger()->counts[0].coins_cents = 0;
    books_ledger()->counts[0].counted_cents = 0;
    CHECK(test, strstr(books_text(&answered, &(bool){false}), "counted 0.00 = coins 0.00 |") != NULL);
}

CTEST_SUITE("view_cash_books_counts",
            {"the_counts_list_shows_the_cash_since_the_count_before", t_the_counts_list_shows_the_cash_since_the_count_before},
            {"the_counts_of_the_month_show_cash_since_the_count_before",
             t_the_counts_of_the_month_show_cash_since_the_count_before},
            {"the_counts_list_shows_the_imported_count", t_the_counts_list_shows_the_imported_count},
            {"an_empty_range_of_counts_says_no_counts", t_an_empty_range_of_counts_says_no_counts},
            {"the_default_counts_range_header_is_what_the_answer_names",
             t_the_default_counts_range_header_is_what_the_answer_names},
            {"each_verdict_band_has_its_words", t_each_verdict_band_has_its_words},
            {"amounts_are_shown_with_two_decimals_and_signed_differences",
             t_amounts_are_shown_with_two_decimals_and_signed_differences},
            {"a_count_without_pieces_or_coins_names_no_pieces", t_a_count_without_pieces_or_coins_names_no_pieces})
