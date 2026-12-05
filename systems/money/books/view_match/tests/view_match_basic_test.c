#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_match/tests/view_match_bench.h"

static bool world(void) {
    vm_account_seed main_account = {.label = "main", .kind = BOOKS_ACCOUNT_BANK, .currency = VM_EUR, .opened = "2026-01-01"};
    return vm_open() && vm_account(&main_account) == 1;
}

static bool silent(uint16_t tool, uint8_t outcome) {
    books_answered answered = vm_answered(tool, outcome);
    return vm_deliver(&answered, "", 0, false) == EVTEST_OK && vm_outputs() == 0u;
}

static void t_a_tool_outside_five_to_nine_gets_no_reply(ctest_t *test) {
    CHECK(test, world());
    for (uint16_t tool = 0; tool < BOOKS_TOOLS; tool++) {
        if (tool >= VIEW_MATCH_FIRST_TOOL && tool <= VIEW_MATCH_LAST_TOOL) continue;
        for (uint8_t outcome = BOOKS_OUTCOME_READ; outcome <= BOOKS_OUTCOME_BROKEN; outcome++) {
            CHECK(test, silent(tool, outcome));
        }
    }
}

static void t_a_text_outcome_prints_its_text_as_an_error(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_MATCH, BOOKS_OUTCOME_BAD_ARGUMENTS);
    CHECK(test, world());
    CHECK(test, vm_error_is(&answered, "items needs at least two entries", "items needs at least two entries\n"));
}

static void t_a_text_outcome_without_a_text_is_not_available(ctest_t *test) {
    CHECK(test, world());
    for (uint16_t tool = VIEW_MATCH_FIRST_TOOL; tool <= VIEW_MATCH_LAST_TOOL; tool++) {
        books_answered answered = vm_answered(tool, BOOKS_OUTCOME_BROKEN);
        CHECK(test, vm_broken_reply(&answered, "", false));
    }
}

static void t_an_outcome_that_does_not_fit_the_tool_is_not_available(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_VOID, BOOKS_OUTCOME_READ);
    CHECK(test, world());
    CHECK(test, vm_broken_reply(&answered, "", false));
    answered = vm_answered(VIEW_MATCH_TOOL_SUGGEST, BOOKS_OUTCOME_DONE);
    CHECK(test, vm_broken_reply(&answered, "", false));
    answered = vm_answered(VIEW_MATCH_TOOL_UNMATCH, BOOKS_OUTCOME_UNCHANGED);
    CHECK(test, vm_broken_reply(&answered, "", false));
}

static void t_a_closed_month_refuses_an_apply(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_APPLY, BOOKS_OUTCOME_REFUSED);
    answered.refusal = PLANNER_FAIL_CLOSED;
    answered.month_day = vm_day("2026-11-01");
    CHECK(test, world());
    CHECK_EQ_STR(test, vm_says(&answered), "Refused: 2026-11 is closed; reopen it first. Nothing changed.\n");
}

static void t_an_apply_without_suggestions_says_so(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_APPLY, BOOKS_OUTCOME_DONE);
    answered.month_day = vm_day("2026-11-01");
    answered.account = 1;
    CHECK(test, world());
    CHECK(test, strncmp(vm_says(&answered), "No certain suggestions for 2026-11 of main.\n", 44) == 0);
}

static void t_apply_stopped_by_the_step_says_call_again(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_APPLY, BOOKS_OUTCOME_DONE);
    answered.month_day = vm_day("2026-11-01");
    answered.count = 40;
    answered.item = 0;
    CHECK(test, world());
    CHECK(test, strstr(vm_says(&answered), "40 more certain suggestions; call again for the rest.\n") != NULL);
}

static void t_a_void_of_a_matched_line_is_refused(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_VOID, BOOKS_OUTCOME_REFUSED);
    answered.refusal = PLANNER_FAIL_IN_MATCH;
    answered.subject = 4;
    answered.match = 2;
    CHECK(test, world());
    CHECK_EQ_STR(test, vm_says(&answered), "Refused: line 4 is in match 2; dissolve it with unmatch first. Nothing changed.\n");
}

static void t_a_void_of_a_voided_statement_is_refused(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_VOID, BOOKS_OUTCOME_REFUSED);
    answered.refusal = PLANNER_FAIL_ALREADY_VOIDED;
    answered.what = BOOKS_VOID_STATEMENT;
    answered.subject = 3;
    CHECK(test, world());
    CHECK_EQ_STR(test, vm_says(&answered), "Refused: statement 3 is already voided; nothing changed.\n");
}

static void t_an_unmatch_of_a_dissolved_match_is_refused(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_UNMATCH, BOOKS_OUTCOME_REFUSED);
    answered.refusal = PLANNER_FAIL_DISSOLVED;
    answered.match = 7;
    CHECK(test, world());
    CHECK_EQ_STR(test, vm_says(&answered), "Refused: match 7 is already dissolved; nothing changed.\n");
}

static void t_a_text_not_as_long_as_its_length_is_not_available(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_MATCH, BOOKS_OUTCOME_BAD_ARGUMENTS);
    vm_direct given = {.tail = (const unsigned char *)"abc", .tail_bytes = 3};
    static vm_capture capture;
    core_str_t text;
    bool is_error = false;
    CHECK(test, world());
    answered.text_bytes = 2;
    vm_direct_run(&answered, &given, &capture);
    CHECK(test, vm_render_payload(capture.bytes, capture.reserved_bytes, &text, &is_error));
    CHECK(test, is_error && text.len == strlen(vm_not_available) && memcmp(text.ptr, vm_not_available, text.len) == 0);
}

static void t_a_void_without_a_known_reason_is_not_available(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_VOID, BOOKS_OUTCOME_DONE);
    vm_statement_seed statement = {.account = 1, .from = "2026-11-01", .until = "2026-11-30", .n_lines = 1};
    vm_line_seed line = {.statement = 1, .booked = "2026-11-05", .amount_cents = 100, .seq = 1, .kind = 1};
    CHECK(test, world() && vm_statement(&statement) == 1 && vm_line(&line) == 1);
    answered.what = BOOKS_VOID_LINE;
    answered.subject = 1;
    answered.reason = 0;
    CHECK(test, vm_broken_reply(&answered, "", false));
    answered.reason = BOOKS_VOID_OTHER;
    CHECK(test, strncmp(vm_says(&answered), "Voided line 1 (other).\n", 23) == 0);
}

static void t_a_missing_read_is_not_available(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_VOID, BOOKS_OUTCOME_REFUSED);
    vm_direct given = {.tail = (const unsigned char *)"", .without_invoices = true};
    static vm_capture capture;
    core_str_t text;
    bool is_error = false;
    CHECK(test, world());
    answered.refusal = PLANNER_FAIL_IN_MATCH;
    vm_direct_run(&answered, &given, &capture);
    CHECK(test, vm_render_payload(capture.bytes, capture.reserved_bytes, &text, &is_error));
    CHECK(test, is_error && text.len == strlen(vm_not_available) && memcmp(text.ptr, vm_not_available, text.len) == 0);
}

static void t_a_missing_scratch_is_not_available(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_VOID, BOOKS_OUTCOME_REFUSED);
    vm_direct given = {.tail = (const unsigned char *)"", .without_scratch = true};
    static vm_capture capture;
    core_str_t text;
    bool is_error = false;
    CHECK(test, world());
    answered.refusal = PLANNER_FAIL_IN_MATCH;
    vm_direct_run(&answered, &given, &capture);
    CHECK(test, vm_render_payload(capture.bytes, capture.reserved_bytes, &text, &is_error));
    CHECK(test, is_error && text.len == strlen(vm_not_available) && memcmp(text.ptr, vm_not_available, text.len) == 0);
}

CTEST_SUITE("view_match_basic",
            {"a_missing_scratch_is_not_available", t_a_missing_scratch_is_not_available},
            {"a_text_not_as_long_as_its_length_is_not_available", t_a_text_not_as_long_as_its_length_is_not_available},
            {"a_void_without_a_known_reason_is_not_available", t_a_void_without_a_known_reason_is_not_available},
            {"a_missing_read_is_not_available", t_a_missing_read_is_not_available},
            {"a_tool_outside_five_to_nine_gets_no_reply", t_a_tool_outside_five_to_nine_gets_no_reply},
            {"a_text_outcome_prints_its_text_as_an_error", t_a_text_outcome_prints_its_text_as_an_error},
            {"a_text_outcome_without_a_text_is_not_available", t_a_text_outcome_without_a_text_is_not_available},
            {"an_outcome_that_does_not_fit_the_tool_is_not_available",
             t_an_outcome_that_does_not_fit_the_tool_is_not_available},
            {"a_closed_month_refuses_an_apply", t_a_closed_month_refuses_an_apply},
            {"an_apply_without_suggestions_says_so", t_an_apply_without_suggestions_says_so},
            {"apply_stopped_by_the_step_says_call_again", t_apply_stopped_by_the_step_says_call_again},
            {"a_void_of_a_matched_line_is_refused", t_a_void_of_a_matched_line_is_refused},
            {"a_void_of_a_voided_statement_is_refused", t_a_void_of_a_voided_statement_is_refused},
            {"an_unmatch_of_a_dissolved_match_is_refused", t_an_unmatch_of_a_dissolved_match_is_refused})
