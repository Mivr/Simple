#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_cash_books/tests/view_cash_books_bench.h"

static money_answered_cash_books listing(const char *date) {
    return books_range(MONEY_TOOL_LIST_CASH_LEDGER, date, date);
}

static void t_a_stored_ledger_of_the_largest_amounts_sums_exactly(ctest_t *test) {
    money_answered_cash_books answered = listing("2026-12-04");
    int64_t total = (int64_t)LEDGER_SHARED_ENTRIES_CAP * INT32_MAX;
    const char *text;
    CHECK(test, books_open());
    for (uint32_t slot = 0; slot < LEDGER_SHARED_ENTRIES_CAP; slot++) {
        books_entry entry = books_entry_of("2026-12-04", LEDGER_SHARED_IN, 100);
        CHECK_EQ_U64(test, books_add(&entry), slot + 1u);
    }
    for (uint32_t slot = 0; slot < LEDGER_SHARED_ENTRIES_CAP; slot++) books_ledger()->entries[slot].amount_cents = INT32_MAX;
    answered.offset = LEDGER_SHARED_ENTRIES_CAP;
    text = books_text(&answered, &(bool){false});
    CHECK_EQ_I64(test, books_cents_after(books_line(text, 1), "Book balance after 2026-12-04: "), total);
}

static void t_stored_counts_past_the_tables_are_read_as_the_tables(ctest_t *test) {
    money_answered_cash_books answered = books_answered(MONEY_TOOL_GET_CASH_BALANCE);
    core_str_t text;
    bool is_error = true;
    CHECK(test, books_story_imported());
    books_ledger()->n_entries = UINT32_MAX;
    books_ledger()->n_counts = UINT32_MAX;
    books_ledger()->n_voids = UINT32_MAX;
    books_ledger()->pool_used = UINT32_MAX;
    CHECK_EQ_I64(test, books_deliver(&answered, "", true), EVTEST_OK);
    CHECK(test, books_rendered(&text, &is_error));
    answered = books_range(MONEY_TOOL_GET_CASH_SUMMARY, "2026-09-01", "2026-09-30");
    CHECK_EQ_I64(test, books_deliver(&answered, "", true), EVTEST_OK);
    CHECK(test, books_rendered(&text, &is_error));
    answered = books_range(MONEY_TOOL_LIST_CASH_COUNTS, "2026-09-01", "2026-09-30");
    CHECK_EQ_I64(test, books_deliver(&answered, "", true), EVTEST_OK);
    CHECK(test, books_rendered(&text, &is_error));
}

static void t_a_stored_time_outside_the_calendar_is_clamped(ctest_t *test) {
    money_answered_cash_books answered = listing("2026-12-04");
    books_entry entry = books_entry_of("2026-12-04", LEDGER_SHARED_IN, 100);
    const char *text;
    CHECK(test, books_open());
    CHECK_EQ_U64(test, books_add(&entry), 1u);
    books_ledger()->entries[0].recorded_utc = INT64_MAX;
    text = books_text(&answered, &(bool){false});
    CHECK(test, strstr(text, "| by Ana Petrova 2199-12-31 ") != NULL);
    books_ledger()->entries[0].recorded_utc = INT64_MIN;
    CHECK(test, strstr(books_text(&answered, &(bool){false}), "| by Ana Petrova 1970-01-01 02:00\n") != NULL);
}

static void t_a_stored_night_outside_the_calendar_is_clamped(ctest_t *test) {
    money_answered_cash_books answered = listing("2026-12-04");
    books_entry entry = books_entry_of("2026-12-04", LEDGER_SHARED_IN, 100);
    CHECK(test, books_open());
    CHECK_EQ_U64(test, books_add(&entry), 1u);
    books_ledger()->entries[0].night = INT32_MAX;
    books_ledger()->order[0] = 0;
    CHECK(test, books_text(&answered, &(bool){false}) != NULL);
    books_ledger()->entries[0].night = INT32_MIN;
    CHECK(test, books_text(&answered, &(bool){false}) != NULL);
}

static void t_a_stored_count_with_the_largest_figures_is_written_whole(ctest_t *test) {
    money_answered_cash_books answered = books_range(MONEY_TOOL_LIST_CASH_COUNTS, "2026-12-05", "2026-12-05");
    books_count count = books_count_of("2026-12-05", 0);
    const char *text;
    CHECK(test, books_open());
    CHECK_EQ_U64(test, books_record(&count), 1u);
    books_ledger()->counts[0].counted_cents = INT32_MAX;
    books_ledger()->counts[0].book_cents = INT64_MIN;
    books_ledger()->counts[0].coins_cents = INT32_MAX;
    for (size_t slot = 0; slot < LEDGER_SHARED_DENOMINATIONS; slot++) books_ledger()->counts[0].pieces[slot] = UINT16_MAX;
    books_ledger()->counts[0].flags = LEDGER_SHARED_COUNT_HAS_PIECES;
    text = books_text(&answered, &(bool){false});
    CHECK(test, strstr(text, "counted 21474836.47 = 65535x500 + 65535x200 + 65535x100") != NULL);
    CHECK(test, strstr(text, "| the book said -92233720368547758.08 when counted") != NULL);
}

static void t_a_stored_difference_of_the_widest_sign_is_signed(ctest_t *test) {
    money_answered_cash_books answered = books_range(MONEY_TOOL_GET_CASH_SUMMARY, "2026-12-05", "2026-12-05");
    books_count count = books_count_of("2026-12-05", 0);
    CHECK(test, books_open());
    CHECK_EQ_U64(test, books_record(&count), 1u);
    books_ledger()->counts[0].counted_cents = INT32_MAX;
    CHECK(test, strstr(books_text(&answered, &(bool){false}), "differences sum +21474836.47; 0 booked as corrections.\n") != NULL);
}

CTEST_SUITE("view_cash_books_stored",
            {"a_stored_ledger_of_the_largest_amounts_sums_exactly", t_a_stored_ledger_of_the_largest_amounts_sums_exactly},
            {"stored_counts_past_the_tables_are_read_as_the_tables", t_stored_counts_past_the_tables_are_read_as_the_tables},
            {"a_stored_time_outside_the_calendar_is_clamped", t_a_stored_time_outside_the_calendar_is_clamped},
            {"a_stored_night_outside_the_calendar_is_clamped", t_a_stored_night_outside_the_calendar_is_clamped},
            {"a_stored_count_with_the_largest_figures_is_written_whole",
             t_a_stored_count_with_the_largest_figures_is_written_whole},
            {"a_stored_difference_of_the_widest_sign_is_signed", t_a_stored_difference_of_the_widest_sign_is_signed})
