#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/monthcheck/tests/monthcheck_world.h"

static monthcheck_list list;
static books_month_figures figures;

static const int64_t payments[BOOKS_AMOUNTS] = {100, 0, 0, 100, 0};

static bool account_with_lines(int64_t first, int64_t second) {
    world_reset();
    return world_account("2026-10-01", NULL) == 1 &&
           world_statement(&(world_statement_spec){.account = 1, .from = "2026-10-01", .until = "2026-11-30",
                                                   .lines = 2, .file = 5}) == 1 &&
           monthcheck_world_line(1, 1, "2026-11-05", first) == 1 && monthcheck_world_line(1, 1, "2026-11-06", second) == 2;
}

static bool account_with_balance(int64_t opening, int64_t closing) {
    world_reset();
    return world_account("2026-10-01", NULL) == 1 &&
           world_statement(&(world_statement_spec){.account = 1, .from = "2026-10-01", .until = "2026-11-30",
                                                   .opening = opening, .closing = closing, .file = 5}) == 1;
}

static uint8_t statements_code(void) {
    if (!world_check("2026-11-01", "2026-12-09", &list)) return UINT8_MAX;
    return list.items[BOOKS_ITEM_STATEMENTS - 1u].code;
}

static bool devices_with_totals(int64_t first, int64_t second) {
    world_reset();
    for (uint8_t device = 1; device <= 2; device++) {
        if (world_device(BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS, "2026-01-01") != device) return false;
        if (!world_report(&(world_report_spec){.device = device, .kind = BOOKS_REPORT_PAYMENTS,
                                               .source = BOOKS_REPORT_PRINTED, .month = "2026-11-01",
                                               .amounts = payments, .file = 7})) {
            return false;
        }
    }
    world_now()->fiscal.book.reports[0].amounts[FISCAL_PAY_TOTAL] = first;
    world_now()->fiscal.book.reports[1].amounts[FISCAL_PAY_TOTAL] = second;
    return world_figures("2026-11-01", &figures);
}

static void t_sum_on_a_stored_line_amount_past_the_limit_is_refused_high(ctest_t *test) {
    CHECK(test, account_with_lines(INT64_MAX, 1));
    CHECK_EQ_U64(test, statements_code(), MONTHCHECK_CODE_STATEMENT_INCOMPLETE);
    CHECK(test, world_figures("2026-11-01", &figures));
    CHECK_EQ_I64(test, figures.bank_net_cents, INT64_MAX);
}

static void t_sum_on_a_stored_line_amount_past_the_limit_is_refused_low(ctest_t *test) {
    CHECK(test, account_with_lines(INT64_MIN, -1));
    CHECK_EQ_U64(test, statements_code(), MONTHCHECK_CODE_STATEMENT_INCOMPLETE);
    CHECK(test, world_figures("2026-11-01", &figures));
    CHECK_EQ_I64(test, figures.bank_net_cents, INT64_MIN);
}

static void t_move_on_a_stored_balance_past_the_limit_is_refused_high(ctest_t *test) {
    CHECK(test, account_with_balance(INT64_MIN, 1));
    CHECK_EQ_U64(test, statements_code(), MONTHCHECK_CODE_STATEMENT_INCOMPLETE);
    CHECK(test, account_with_balance(INT64_MIN, 0));
    CHECK_EQ_U64(test, statements_code(), MONTHCHECK_CODE_STATEMENT_INCOMPLETE);
}

static void t_move_on_a_stored_balance_past_the_limit_is_refused_low(ctest_t *test) {
    CHECK(test, account_with_balance(INT64_MAX, -2));
    CHECK_EQ_U64(test, statements_code(), MONTHCHECK_CODE_STATEMENT_INCOMPLETE);
    CHECK(test, account_with_balance(INT64_MAX, INT64_MAX));
    CHECK_EQ_U64(test, statements_code(), MONTHCHECK_CODE_NONE);
}

static void t_total_on_a_stored_fiscal_report_past_the_limit_saturates_high(ctest_t *test) {
    CHECK(test, devices_with_totals(INT64_MAX, 5));
    CHECK_EQ_I64(test, figures.fiscal_cents, INT64_MAX);
    CHECK(test, devices_with_totals(INT64_MAX - 4, 4));
    CHECK_EQ_I64(test, figures.fiscal_cents, INT64_MAX);
}

static void t_total_on_a_stored_fiscal_report_past_the_limit_saturates_low(ctest_t *test) {
    CHECK(test, devices_with_totals(INT64_MIN, -5));
    CHECK_EQ_I64(test, figures.fiscal_cents, INT64_MIN);
    CHECK(test, devices_with_totals(INT64_MIN + 4, -3));
    CHECK_EQ_I64(test, figures.fiscal_cents, INT64_MIN + 1);
}

static void t_the_unmatched_raise_on_a_stored_amount_past_the_limit_is_refused(ctest_t *test) {
    world_raise raise;
    CHECK(test, account_with_lines(INT64_MAX, 7));
    CHECK(test, monthcheck_world_cash("2026-11-20", LEDGER_SHARED_OUT, 300) == 1);
    CHECK_EQ_U64(test, world_tick(world_utc("2026-12-09", WORLD_NOON), &raise), 1);
    CHECK_EQ_U64(test, raise.kind, BOOKS_NOTIFY_STATEMENT_MISSING);
    CHECK_EQ_U64(test, world_tick(world_utc("2026-12-09", WORLD_NOON + 1), &raise), 0);
    CHECK(test, world_check("2026-11-01", "2026-12-09", &list));
    CHECK_EQ_U64(test, list.items[BOOKS_ITEM_BANK_MATCHED - 1u].state, MONTHCHECK_UNKNOWN);
    CHECK_EQ_U64(test, list.items[BOOKS_ITEM_CASH - 1u].state, MONTHCHECK_UNKNOWN);
    CHECK_EQ_U64(test, world_tick(world_utc("2026-12-11", WORLD_NOON), &raise), 1);
    CHECK_EQ_U64(test, raise.kind, BOOKS_NOTIFY_MONTH_OPEN);
}

CTEST_SUITE("monthcheck_limits",
            {"sum_on_a_stored_line_amount_past_the_limit_is_refused_high",
             t_sum_on_a_stored_line_amount_past_the_limit_is_refused_high},
            {"sum_on_a_stored_line_amount_past_the_limit_is_refused_low",
             t_sum_on_a_stored_line_amount_past_the_limit_is_refused_low},
            {"move_on_a_stored_balance_past_the_limit_is_refused_high",
             t_move_on_a_stored_balance_past_the_limit_is_refused_high},
            {"move_on_a_stored_balance_past_the_limit_is_refused_low",
             t_move_on_a_stored_balance_past_the_limit_is_refused_low},
            {"total_on_a_stored_fiscal_report_past_the_limit_saturates_high",
             t_total_on_a_stored_fiscal_report_past_the_limit_saturates_high},
            {"total_on_a_stored_fiscal_report_past_the_limit_saturates_low",
             t_total_on_a_stored_fiscal_report_past_the_limit_saturates_low},
            {"the_unmatched_raise_on_a_stored_amount_past_the_limit_is_refused",
             t_the_unmatched_raise_on_a_stored_amount_past_the_limit_is_refused})
