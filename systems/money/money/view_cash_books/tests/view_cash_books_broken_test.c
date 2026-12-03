#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_cash_books/tests/view_cash_books_bench.h"

static const char internal[] = "the cash ledger is not available.\n";

static money_answered_cash_books listing(void) {
    return books_range(MONEY_TOOL_LIST_CASH_LEDGER, "2026-12-01", "2026-12-03");
}

static void t_an_argument_error_is_written_with_its_newline_for_every_tool(ctest_t *test) {
    CHECK(test, books_open());
    for (uint16_t tool = MONEY_TOOL_LIST_CASH_LEDGER; tool <= MONEY_TOOL_LIST_CASH_COUNTS; tool++) {
        money_answered_cash_books answered = books_answered(tool);
        CHECK(test, books_refuses(&answered, "offset: give a whole number from 0 to 6656.", "offset: give a whole number from 0 to 6656.\n"));
    }
}

static void t_an_internal_failure_text_is_written_with_its_newline(ctest_t *test) {
    money_answered_cash_books answered = books_answered(MONEY_TOOL_GET_CASH_SUMMARY);
    core_str_t text;
    bool is_error = false;
    CHECK(test, books_open());
    answered.outcome = MONEY_BOOKS_BROKEN;
    CHECK_EQ_I64(test, books_deliver(&answered, "the cash ledger is not available.", false), EVTEST_OK);
    CHECK(test, books_rendered(&text, &is_error) && is_error);
    CHECK_EQ_U64(test, text.len, strlen(internal));
    CHECK(test, memcmp(text.ptr, internal, text.len) == 0);
}

static void t_an_unknown_argument_text_keeps_every_byte(ctest_t *test) {
    money_answered_cash_books answered = books_answered(MONEY_TOOL_LIST_CASH_LEDGER);
    CHECK(test, books_open());
    CHECK(test, books_refuses(&answered, "unknown argument: \xD0\x92\xD0\xB5.", "unknown argument: \xD0\x92\xD0\xB5.\n"));
}

static void t_a_tool_that_is_not_a_cash_read_is_broken(ctest_t *test) {
    CHECK(test, books_open());
    for (uint16_t tool = 0; tool < MONEY_TOOL_LIST_CASH_LEDGER; tool++) {
        money_answered_cash_books answered = books_answered(tool);
        CHECK(test, books_broken_reply(&answered, "", true));
    }
    for (uint16_t tool = MONEY_TOOL_LIST_CASH_COUNTS + 1u; tool <= MONEY_TOOLS + 2u; tool++) {
        money_answered_cash_books answered = books_answered(tool);
        CHECK(test, books_broken_reply(&answered, "", true));
    }
}

static void t_an_outcome_no_read_tool_gives_is_broken(ctest_t *test) {
    CHECK(test, books_open());
    for (uint16_t outcome = 0; outcome < 256u; outcome += 1u) {
        money_answered_cash_books answered = listing();
        answered.outcome = (uint8_t)outcome;
        if (outcome == MONEY_BOOKS_READ || outcome == MONEY_BOOKS_BAD_ARGUMENTS || outcome == MONEY_BOOKS_BROKEN) continue;
        CHECK(test, books_broken_reply(&answered, "", true));
    }
}

static void t_a_text_answer_with_no_text_is_broken(ctest_t *test) {
    money_answered_cash_books answered = listing();
    CHECK(test, books_open());
    answered.outcome = MONEY_BOOKS_BAD_ARGUMENTS;
    CHECK(test, books_broken_reply(&answered, "", true));
    answered.outcome = MONEY_BOOKS_BROKEN;
    CHECK(test, books_broken_reply(&answered, "", true));
}

static void t_a_read_with_a_text_is_broken(ctest_t *test) {
    money_answered_cash_books answered = listing();
    CHECK(test, books_open());
    CHECK(test, books_broken_reply(&answered, "stray", true));
}

static void t_a_range_the_ask_never_gives_is_broken(ctest_t *test) {
    money_answered_cash_books answered = listing();
    CHECK(test, books_open());
    answered.first_night = books_day("2026-12-05");
    answered.last_night = books_day("2026-12-04");
    CHECK(test, books_broken_reply(&answered, "", true));
    answered = listing();
    answered.last_night = answered.first_night + 366;
    CHECK(test, books_broken_reply(&answered, "", true));
    answered.last_night = answered.first_night + 365;
    CHECK(test, !books_broken_reply(&answered, "", true));
    answered.first_night = -1;
    CHECK(test, books_broken_reply(&answered, "", true));
    answered = listing();
    answered.last_night = MONEY_NIGHT_MAX + 1;
    answered.first_night = answered.last_night;
    CHECK(test, books_broken_reply(&answered, "", true));
}

static void t_a_filter_the_ask_never_gives_is_broken(ctest_t *test) {
    money_answered_cash_books answered = listing();
    CHECK(test, books_open());
    answered.kind = MONEY_LEDGER_KINDS + 1u;
    CHECK(test, books_broken_reply(&answered, "", true));
    answered = listing();
    answered.category = MONEY_LEDGER_CATEGORIES + 1u;
    CHECK(test, books_broken_reply(&answered, "", true));
    answered = listing();
    answered.direction = MONEY_LEDGER_OUT + 1u;
    CHECK(test, books_broken_reply(&answered, "", true));
}

static void t_a_balance_night_outside_the_ledger_years_is_broken(ctest_t *test) {
    money_answered_cash_books answered = books_answered(MONEY_TOOL_GET_CASH_BALANCE);
    CHECK(test, books_open());
    answered.night_given = 1;
    answered.night = -1;
    CHECK(test, books_broken_reply(&answered, "", true));
    answered.night = MONEY_NIGHT_MAX + 1;
    CHECK(test, books_broken_reply(&answered, "", true));
}

static bool direct_is_broken(const books_direct *given) {
    money_answered_cash_books answered = listing();
    static books_book book;
    answered.text_bytes = (uint16_t)given->tail_bytes;
    books_direct_run(&answered, given, &book);
    if (book.commits != 1u || book.reserved_kind != MONEY_CALL_REPLY) return false;
    return book.reserved_bytes > CALL_REPLY_BYTES;
}

static void t_a_missing_selector_or_scratch_is_broken_and_still_answered(ctest_t *test) {
    books_direct without_ledger = {.without_ledger = true};
    books_direct without_sales = {.without_sales = true};
    books_direct without_venue = {.without_venue = true};
    books_direct without_scratch = {.without_scratch = true};
    CHECK(test, books_open());
    CHECK(test, direct_is_broken(&without_ledger));
    CHECK(test, direct_is_broken(&without_sales));
    CHECK(test, direct_is_broken(&without_venue));
    CHECK(test, direct_is_broken(&without_scratch));
}

static void t_a_text_length_unlike_the_tail_is_broken(ctest_t *test) {
    money_answered_cash_books answered = listing();
    static books_book book;
    books_direct given = {.tail = "abc", .tail_bytes = 3};
    CHECK(test, books_open());
    answered.outcome = MONEY_BOOKS_BAD_ARGUMENTS;
    answered.text_bytes = 2;
    books_direct_run(&answered, &given, &book);
    CHECK_EQ_U64(test, book.commits, 1u);
    CHECK_EQ_U64(test, book.reserved_bytes > CALL_REPLY_BYTES, 1u);
}

CTEST_SUITE("view_cash_books_broken",
            {"an_argument_error_is_written_with_its_newline_for_every_tool",
             t_an_argument_error_is_written_with_its_newline_for_every_tool},
            {"an_internal_failure_text_is_written_with_its_newline", t_an_internal_failure_text_is_written_with_its_newline},
            {"an_unknown_argument_text_keeps_every_byte", t_an_unknown_argument_text_keeps_every_byte},
            {"a_tool_that_is_not_a_cash_read_is_broken", t_a_tool_that_is_not_a_cash_read_is_broken},
            {"an_outcome_no_read_tool_gives_is_broken", t_an_outcome_no_read_tool_gives_is_broken},
            {"a_text_answer_with_no_text_is_broken", t_a_text_answer_with_no_text_is_broken},
            {"a_read_with_a_text_is_broken", t_a_read_with_a_text_is_broken},
            {"a_range_the_ask_never_gives_is_broken", t_a_range_the_ask_never_gives_is_broken},
            {"a_filter_the_ask_never_gives_is_broken", t_a_filter_the_ask_never_gives_is_broken},
            {"a_balance_night_outside_the_ledger_years_is_broken", t_a_balance_night_outside_the_ledger_years_is_broken},
            {"a_missing_selector_or_scratch_is_broken_and_still_answered",
             t_a_missing_selector_or_scratch_is_broken_and_still_answered},
            {"a_text_length_unlike_the_tail_is_broken", t_a_text_length_unlike_the_tail_is_broken})
