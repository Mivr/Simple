#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_lines/tests/view_lines_bench.h"

enum { MANY_LINES = 600, KIND_FEE = 2, DAYS = 30 };

static bool many(void) {
    lines_account_seed account = {.label = "bank-main", .kind = BOOKS_ACCOUNT_BANK, .currency = LINES_EUR, .opened = "2025-01-01"};
    lines_statement_seed statement = {.account = 1, .from = "2026-11-01", .until = "2026-11-30"};
    bankbook_book *book;
    if (!lines_open() || lines_account(&account) != 1 || lines_statement(&statement) != 1) return false;
    book = lines_book();
    for (uint32_t index = 0; index < MANY_LINES; index++) {
        bankbook_line *record = &book->lines[index];
        record->line = (books_bankbook_line_set){.line = index + 1u, .statement = 1, .account = 1, .kind = KIND_FEE,
                                                 .booked_day = lines_day("2026-11-01") + (int32_t)(index % DAYS),
                                                 .amount_cents = -40, .seq = (uint16_t)(index + 1u)};
    }
    book->n_lines = MANY_LINES;
    return true;
}

static books_answered november(uint32_t offset) {
    books_answered answered = lines_listing(BOOKS_FROM_BANK, BOOKS_STATUS_UNMATCHED, "2026-11-01", "2026-11-30");
    answered.month_day = lines_day("2026-11-01");
    answered.month_given = 1;
    answered.offset = offset;
    return answered;
}

static void t_lines_are_cut_at_the_budget(ctest_t *test) {
    books_answered answered = november(0);
    const char *text;
    CHECK(test, many());
    text = lines_says(&answered);
    CHECK_EQ_U64(test, lines_rows(text), 374);
    CHECK_EQ_STR(test, lines_row(text, 0), "Bank lines 2026-11: 600 lines, in 0.00 EUR, out -240.00 EUR; unmatched 600, 240.00 EUR.");
    CHECK_EQ_STR(test, lines_row(text, 372), "Line 349 | 2026-11-19 | bank-main | -0.40 EUR | fee | unmatched");
    CHECK_EQ_STR(test, lines_row(text, 373), "228 more not shown; call again with offset 372.");
}

static void t_the_next_page_continues_where_the_cut_was(ctest_t *test) {
    books_answered answered = november(372);
    const char *text;
    CHECK(test, many());
    text = lines_says(&answered);
    CHECK_EQ_U64(test, lines_rows(text), 229);

    CHECK_EQ_STR(test, lines_row(text, 228), "Line 600 | 2026-11-30 | bank-main | -0.40 EUR | fee | unmatched");
}

static void t_an_offset_past_the_end_shows_nothing_and_no_cut(ctest_t *test) {
    books_answered answered = november(600);
    CHECK(test, many());
    CHECK_EQ_STR(test, lines_row(lines_says(&answered), 1), "No unmatched lines.");
}

CTEST_SUITE("view_lines_budget",
            {"lines_are_cut_at_the_budget", t_lines_are_cut_at_the_budget},
            {"the_next_page_continues_where_the_cut_was", t_the_next_page_continues_where_the_cut_was},
            {"an_offset_past_the_end_shows_nothing_and_no_cut", t_an_offset_past_the_end_shows_nothing_and_no_cut})
