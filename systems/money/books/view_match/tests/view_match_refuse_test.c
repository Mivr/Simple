#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_match/tests/view_match_bench.h"

enum { MANY_LINES = 400 };

static bool world(void) {
    vm_account_seed main_account = {.label = "main", .kind = BOOKS_ACCOUNT_BANK, .currency = VM_EUR, .opened = "2026-01-01"};
    vm_statement_seed statement = {.account = 1, .from = "2026-11-01", .until = "2026-11-30", .n_lines = MANY_LINES};
    return vm_open() && vm_account(&main_account) == 1 && vm_statement(&statement) == 1;
}

static bool many_lines(void) {
    for (uint32_t place = 0; place < MANY_LINES; place++) {
        vm_line_seed line = {.statement = 1, .booked = "2026-11-05", .amount_cents = 1000 + (int64_t)place, .seq = (uint16_t)(place + 1u),
                             .kind = 1, .name = "Sample Supplier", .reference = "reference text"};
        if (vm_line(&line) != place + 1u) return false;
    }
    return true;
}

static books_answered suggest(uint32_t offset) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_SUGGEST, BOOKS_OUTCOME_READ);
    answered.from_day = vm_day("2026-11-01");
    answered.to_day = vm_day("2026-11-30");
    answered.source = BOOKS_FROM_BANK;
    answered.count = MANY_LINES;
    answered.offset = offset;
    return answered;
}

static void t_a_long_suggestion_list_is_cut_with_its_offset(ctest_t *test) {
    books_answered answered = suggest(0);
    const char *text;
    const char *note;
    CHECK(test, world() && many_lines());
    text = vm_says(&answered);
    note = strstr(text, " more not shown; call again with offset ");
    CHECK(test, strlen(text) <= 24000u);
    CHECK(test, note != NULL);
    CHECK(test, note != NULL && (size_t)(note - text) <= 24000u - 128u);
}

static void t_the_next_page_starts_at_the_offset(ctest_t *test) {
    books_answered answered = suggest(399);
    CHECK(test, world() && many_lines());
    CHECK(test, strstr(vm_says(&answered), "Line 400 | ") != NULL);
    CHECK(test, strstr(vm_says(&answered), "Line 399 | ") == NULL);
    CHECK(test, strstr(vm_says(&answered), "not shown") == NULL);
}

static void t_a_query_the_ask_never_gives_is_not_available(ctest_t *test) {
    books_answered answered = suggest(0);
    CHECK(test, world());
    answered.to_day = answered.from_day + 80;
    CHECK(test, vm_broken_reply(&answered, "", false));
    answered = suggest(20000);
    CHECK(test, vm_broken_reply(&answered, "", false));
    answered = suggest(0);
    answered.account = 2;
    answered.source = BOOKS_FROM_CASH;
    CHECK(test, vm_broken_reply(&answered, "", false));
}

static void t_an_unbalanced_match_refusal_ends_with_a_full_stop(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_MATCH, BOOKS_OUTCOME_REFUSED);
    answered.refusal = PLANNER_FAIL_UNBALANCED;
    answered.count = 2;
    answered.money_cents = -2000;
    answered.explained_cents = 1500;
    CHECK(test, world());
    CHECK(test, strstr(vm_says(&answered), "Nothing changed.\n") != NULL);
}

static void t_a_closed_month_refuses_a_match_with_a_full_stop(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_MATCH, BOOKS_OUTCOME_REFUSED);
    answered.refusal = PLANNER_FAIL_CLOSED;
    answered.month_day = vm_day("2026-10-01");
    CHECK(test, world());
    CHECK_EQ_STR(test, vm_says(&answered), "Refused: 2026-10 is closed; reopen it first. Nothing changed.\n");
}

static void t_an_other_refusal_ends_with_a_semicolon(ctest_t *test) {
    books_answered answered = vm_answered(VIEW_MATCH_TOOL_MATCH, BOOKS_OUTCOME_REFUSED);
    answered.refusal = PLANNER_FAIL_VOIDED;
    answered.item_kind = BOOKS_MEMBER_LINE;
    answered.subject = 3;
    CHECK(test, world());
    CHECK(test, strstr(vm_says(&answered), "; nothing changed.\n") != NULL);
}

CTEST_SUITE("view_match_refuse",
            {"a_long_suggestion_list_is_cut_with_its_offset", t_a_long_suggestion_list_is_cut_with_its_offset},
            {"the_next_page_starts_at_the_offset", t_the_next_page_starts_at_the_offset},
            {"a_query_the_ask_never_gives_is_not_available", t_a_query_the_ask_never_gives_is_not_available},
            {"an_unbalanced_match_refusal_ends_with_a_full_stop", t_an_unbalanced_match_refusal_ends_with_a_full_stop},
            {"a_closed_month_refuses_a_match_with_a_full_stop", t_a_closed_month_refuses_a_match_with_a_full_stop},
            {"an_other_refusal_ends_with_a_semicolon", t_an_other_refusal_ends_with_a_semicolon})
