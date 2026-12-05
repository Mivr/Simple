#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_lines/tests/view_lines_bench.h"

static bool world(void) {
    lines_account_seed main_account = {.label = "main", .kind = BOOKS_ACCOUNT_BANK, .currency = LINES_EUR, .opened = "2026-01-01"};
    return lines_open() && lines_account(&main_account) == 1;
}

static bool direct_says(const books_answered *answered, const lines_direct *given, const char *expected, bool error) {
    static lines_capture capture;
    core_str_t text;
    bool is_error = false;
    lines_direct_run(answered, given, &capture);
    if (capture.reserves != 1u || capture.commits != 1u || capture.reserved_kind != BOOKS_CALL_REPLY) return false;
    if (!lines_render_payload(capture.bytes, capture.reserved_bytes, &text, &is_error)) return false;
    return is_error == error && text.len == strlen(expected) && memcmp(text.ptr, expected, text.len) == 0;
}

static lines_direct plain(void) {
    lines_direct given = {.tail = (const unsigned char *)"", .tail_bytes = 0};
    return given;
}

static bool direct_broken(const books_answered *answered) {
    lines_direct given = plain();
    return direct_says(answered, &given, lines_not_available, true);
}

static bool silent(uint16_t tool, uint8_t outcome, bool stored) {
    books_answered answered = lines_answered(tool, outcome);
    return lines_deliver(&answered, "", 0, stored) == EVTEST_OK && lines_outputs() == 0u;
}

static void t_a_tool_of_another_group_gets_no_reply(ctest_t *test) {
    CHECK(test, world());
    for (uint16_t tool = VIEW_LINES_TOOLS; tool < BOOKS_TOOLS; tool++) {
        for (uint8_t outcome = BOOKS_OUTCOME_READ; outcome <= BOOKS_OUTCOME_BROKEN; outcome++) {
            CHECK(test, silent(tool, outcome, false));
        }
    }
    CHECK(test, silent(VIEW_LINES_TOOLS, BOOKS_OUTCOME_READ, true));
}

static void t_an_unknown_outcome_of_another_group_gets_no_reply(ctest_t *test) {
    static lines_capture capture;
    lines_direct given = plain();
    CHECK(test, world());
    for (uint16_t tool = VIEW_LINES_TOOLS; tool < BOOKS_TOOLS; tool++) {
        books_answered answered = lines_answered(tool, 0);
        lines_direct_run(&answered, &given, &capture);
        CHECK_EQ_U64(test, capture.reserves, 0);
    }
}

static void t_a_batch_of_another_group_gets_no_reply(ctest_t *test) {
    books_answered_batch answered = lines_batch_answered(1, 1, BOOKS_OUTCOME_DONE);
    books_line_result result = lines_result(BOOKS_LINE_RECORDED, "2026-11-04", 500, 0);
    CHECK(test, world());
    for (uint16_t tool = VIEW_LINES_TOOLS; tool < BOOKS_TOOLS; tool++) {
        answered.call.ticket.tool = tool;
        CHECK(test, lines_deliver_batch(&answered, &result, false) == EVTEST_OK && lines_outputs() == 0u);
    }
}

static void t_a_tool_the_ask_never_gives_is_not_available(ctest_t *test) {
    CHECK(test, world());
    for (uint16_t tool = BOOKS_TOOLS; tool <= CALL_TOOL_MAX; tool++) {
        books_answered answered = lines_answered(tool, BOOKS_OUTCOME_READ);
        CHECK(test, lines_broken_reply(&answered, "", false));
    }
    CHECK(test, silent(BOOKS_TOOLS, BOOKS_OUTCOME_BROKEN, false) == false);
}

static void t_an_outcome_that_does_not_fit_the_tool_is_not_available(ctest_t *test) {
    books_answered answered = lines_answered(VIEW_LINES_TOOL_ACCOUNTS, BOOKS_OUTCOME_DONE);
    CHECK(test, world());
    CHECK(test, lines_broken_reply(&answered, "", false));
    answered = lines_answered(VIEW_LINES_TOOL_SET_ACCOUNT, BOOKS_OUTCOME_READ);
    CHECK(test, lines_broken_reply(&answered, "", false));
    answered = lines_answered(VIEW_LINES_TOOL_SUBMIT_STATEMENT, BOOKS_OUTCOME_READ);
    CHECK(test, lines_broken_reply(&answered, "", false));
    answered = lines_answered(VIEW_LINES_TOOL_SUBMIT_LINES, BOOKS_OUTCOME_DONE);
    CHECK(test, lines_broken_reply(&answered, "", false));
    answered = lines_answered(VIEW_LINES_TOOL_LINES, BOOKS_OUTCOME_UNCHANGED);
    CHECK(test, lines_broken_reply(&answered, "", false));
    answered = lines_answered(VIEW_LINES_TOOL_LINES, 0);
    CHECK(test, direct_broken(&answered));
}

static void t_a_text_outcome_without_a_text_is_not_available(ctest_t *test) {
    books_answered answered = lines_answered(VIEW_LINES_TOOL_LINES, BOOKS_OUTCOME_BAD_ARGUMENTS);
    CHECK(test, world());
    CHECK(test, lines_broken_reply(&answered, "", false));
    answered.outcome = BOOKS_OUTCOME_BROKEN;
    CHECK(test, lines_broken_reply(&answered, "", false));
}

static void t_a_read_with_a_text_is_not_available(ctest_t *test) {
    books_answered answered = lines_answered(VIEW_LINES_TOOL_ACCOUNTS, BOOKS_OUTCOME_READ);
    CHECK(test, world());
    CHECK(test, lines_broken_reply(&answered, "x", false));
    answered = lines_answered(VIEW_LINES_TOOL_SET_ACCOUNT, BOOKS_OUTCOME_DONE);
    CHECK(test, lines_broken_reply(&answered, "x", false));
}

static void t_a_text_not_as_long_as_its_length_is_not_available(ctest_t *test) {
    books_answered answered = lines_answered(VIEW_LINES_TOOL_LINES, BOOKS_OUTCOME_BAD_ARGUMENTS);
    lines_direct given = plain();
    CHECK(test, world());
    answered.text_bytes = 5;
    given.tail = (const unsigned char *)"abc";
    given.tail_bytes = 3;
    CHECK(test, direct_says(&answered, &given, lines_not_available, true));
    answered.text_bytes = 3;
    CHECK(test, direct_says(&answered, &given, "abc\n", true));
}

static void t_a_missing_selector_or_scratch_is_not_available(ctest_t *test) {
    books_answered answered = lines_listing(BOOKS_FROM_BANK, BOOKS_STATUS_ALL, "2026-11-01", "2026-11-30");
    lines_direct given = plain();
    CHECK(test, world());
    CHECK(test, direct_says(&answered, &given, "Bank lines 2026-11-01 to 2026-11-30: 0 lines, in 0.00 EUR, out 0.00 EUR; unmatched 0, 0.00 EUR.\n", false));
    given.without_book = true;
    CHECK(test, direct_says(&answered, &given, lines_not_available, true));
    given = plain();
    given.without_matches = true;
    CHECK(test, direct_says(&answered, &given, lines_not_available, true));
    given = plain();
    given.without_ledger = true;
    CHECK(test, direct_says(&answered, &given, lines_not_available, true));
    given = plain();
    given.without_scratch = true;
    CHECK(test, direct_says(&answered, &given, lines_not_available, true));
}

static bool listing_broken(uint8_t source, uint8_t status, const char *from, const char *until) {
    books_answered answered = lines_listing(source, status, from, until);
    return direct_broken(&answered);
}

static void t_a_listing_the_ask_never_gives_is_not_available(ctest_t *test) {
    books_answered answered = lines_listing(BOOKS_FROM_BANK, BOOKS_STATUS_ALL, "2026-11-01", "2026-11-30");
    CHECK(test, world());
    CHECK(test, listing_broken(0, BOOKS_STATUS_ALL, "2026-11-01", "2026-11-30"));
    CHECK(test, listing_broken(3, BOOKS_STATUS_ALL, "2026-11-01", "2026-11-30"));
    CHECK(test, listing_broken(BOOKS_FROM_BANK, 0, "2026-11-01", "2026-11-30"));
    CHECK(test, listing_broken(BOOKS_FROM_BANK, 4, "2026-11-01", "2026-11-30"));
    CHECK(test, listing_broken(BOOKS_FROM_BANK, BOOKS_STATUS_ALL, "2026-11-30", "2026-11-01"));
    answered.account = 17;
    CHECK(test, direct_broken(&answered));
    answered = lines_listing(BOOKS_FROM_CASH, BOOKS_STATUS_ALL, "2026-11-01", "2026-11-30");
    answered.account = 1;
    CHECK(test, direct_broken(&answered));
    answered = lines_listing(BOOKS_FROM_BANK, BOOKS_STATUS_ALL, "2026-11-01", "2026-11-30");
    answered.offset = BOOKS_OFFSET_MAX + 1u;
    CHECK(test, direct_broken(&answered));
}

static void t_a_stored_record_is_answered_like_a_new_one(ctest_t *test) {
    books_answered answered = lines_answered(VIEW_LINES_TOOL_LINES, BOOKS_OUTCOME_READ);
    CHECK(test, world());
    CHECK(test, lines_broken_reply(&answered, "", true));
    answered = lines_answered(VIEW_LINES_TOOL_ACCOUNTS, BOOKS_OUTCOME_READ);
    answered.month_day = lines_day("2026-11-01");
    answered.month_given = 1;
    CHECK_EQ_STR(test, lines_row(lines_says(&answered), 0), "Accounts: 1.");
    CHECK(test, lines_deliver(&answered, "", 0, true) == EVTEST_OK && lines_outputs() == 1u);
}

CTEST_SUITE("view_lines_broken",
            {"a_tool_of_another_group_gets_no_reply", t_a_tool_of_another_group_gets_no_reply},
            {"an_unknown_outcome_of_another_group_gets_no_reply", t_an_unknown_outcome_of_another_group_gets_no_reply},
            {"a_batch_of_another_group_gets_no_reply", t_a_batch_of_another_group_gets_no_reply},
            {"a_tool_the_ask_never_gives_is_not_available", t_a_tool_the_ask_never_gives_is_not_available},
            {"an_outcome_that_does_not_fit_the_tool_is_not_available",
             t_an_outcome_that_does_not_fit_the_tool_is_not_available},
            {"a_text_outcome_without_a_text_is_not_available", t_a_text_outcome_without_a_text_is_not_available},
            {"a_read_with_a_text_is_not_available", t_a_read_with_a_text_is_not_available},
            {"a_text_not_as_long_as_its_length_is_not_available", t_a_text_not_as_long_as_its_length_is_not_available},
            {"a_missing_selector_or_scratch_is_not_available", t_a_missing_selector_or_scratch_is_not_available},
            {"a_listing_the_ask_never_gives_is_not_available", t_a_listing_the_ask_never_gives_is_not_available},
            {"a_stored_record_is_answered_like_a_new_one", t_a_stored_record_is_answered_like_a_new_one})
