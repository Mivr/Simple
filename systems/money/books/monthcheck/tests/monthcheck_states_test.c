#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/monthcheck/tests/monthcheck_world.h"

static monthcheck_list list;

static const monthcheck_item *item(uint8_t kind) {
    return &list.items[kind - 1u];
}

static bool check_on(const char *today) {
    return world_check("2026-11-01", today, &list);
}

static bool second_account(const char *opened, const char *closed) {
    return world_account(opened, closed) == 2;
}

static uint16_t second_statement(const char *from, const char *until, int64_t balance, uint32_t file) {
    return world_statement(&(world_statement_spec){.account = 2, .from = from, .until = until, .opening = balance,
                                                   .closing = balance, .lines = 0, .file = file});
}

static bool mark(uint8_t action, uint8_t subject, int64_t decided_s) {
    return world_mark(&(world_mark_spec){.month = "2026-11-01", .item = BOOKS_ITEM_STATEMENTS, .action = action,
                                         .subject = subject, .decided_s = decided_s});
}

static void t_a_clean_month_is_done_and_ready_from_the_eighth(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, check_on("2026-12-08"));
    for (uint8_t kind = BOOKS_ITEM_STATEMENTS; kind <= BOOKS_ITEM_UNDOCUMENTED_REVIEWED; kind++) {
        CHECK_EQ_U64(test, item(kind)->state, MONTHCHECK_DONE);
        CHECK_EQ_U64(test, item(kind)->code, MONTHCHECK_CODE_NONE);
    }
    CHECK_EQ_U64(test, item(BOOKS_ITEM_PACKAGE_SENT)->state, MONTHCHECK_NOT_YET);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_PACKAGE_SENT)->code, MONTHCHECK_CODE_NOT_CONFIRMED);
    CHECK_EQ_U64(test, list.ready, 1);
    CHECK_EQ_U64(test, list.closed, 0);
    CHECK_EQ_U64(test, list.changed, 0);
    CHECK_EQ_I64(test, list.month_day, world_day("2026-11-01"));
    CHECK_EQ_I64(test, list.close_from_day, world_day("2026-12-08"));
}

static void t_target_days_are_days_of_the_next_month(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, check_on("2026-12-07"));
    CHECK_EQ_U64(test, list.ready, 0);
    CHECK_EQ_I64(test, item(BOOKS_ITEM_STATEMENTS)->target_day, world_day("2026-12-03"));
    CHECK_EQ_I64(test, item(BOOKS_ITEM_FISCAL)->target_day, world_day("2026-12-08"));
    CHECK_EQ_I64(test, item(BOOKS_ITEM_INVOICES)->target_day, world_day("2026-12-05"));
    CHECK_EQ_I64(test, item(BOOKS_ITEM_BANK_MATCHED)->target_day, world_day("2026-12-09"));
    CHECK_EQ_I64(test, item(BOOKS_ITEM_CASH)->target_day, world_day("2026-12-09"));
    CHECK_EQ_I64(test, item(BOOKS_ITEM_SHIFTS)->target_day, world_day("2026-12-05"));
    CHECK_EQ_I64(test, item(BOOKS_ITEM_PAPER_INVOICES_SCANNED)->target_day, world_day("2026-12-05"));
    CHECK_EQ_I64(test, item(BOOKS_ITEM_UNDOCUMENTED_REVIEWED)->target_day, world_day("2026-12-09"));
    CHECK_EQ_I64(test, item(BOOKS_ITEM_PACKAGE_SENT)->target_day, world_day("2026-12-10"));
}

static void t_a_month_before_the_first_account_is_before_the_books(ctest_t *test) {
    monthcheck_inputs inputs;
    CHECK(test, world_clean_month());
    inputs = monthcheck_world_inputs();
    CHECK_EQ_I64(test, monthcheck_first_month(&inputs), world_day("2026-10-01"));
    CHECK(test, world_check("2026-09-01", "2026-12-08", &list));
    for (uint8_t kind = BOOKS_ITEM_STATEMENTS; kind <= BOOKS_ITEM_PACKAGE_SENT; kind++) {
        CHECK_EQ_U64(test, item(kind)->state, MONTHCHECK_BEFORE_BOOKS);
    }
    CHECK_EQ_U64(test, list.ready, 0);
    inputs.bank = NULL;
    CHECK_EQ_I64(test, monthcheck_first_month(&inputs), 0);
    CHECK_EQ_I64(test, monthcheck_first_month(NULL), 0);
}

static bool check_without(monthcheck_inputs *inputs) {
    bool checked = monthcheck_check(inputs, world_day("2026-11-01"), world_day("2026-12-08"), &list);
    *inputs = monthcheck_world_inputs();
    return checked;
}

static void t_a_missing_slice_makes_its_items_unknown(ctest_t *test) {
    monthcheck_inputs inputs;
    books_month_figures figures;
    CHECK(test, world_clean_month());
    inputs = monthcheck_world_inputs();
    inputs.recon = NULL;
    CHECK(test, !monthcheck_figures(&inputs, world_day("2026-11-01"), &figures));
    CHECK(test, check_without(&inputs));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_BANK_MATCHED)->state, MONTHCHECK_UNKNOWN);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_CASH)->state, MONTHCHECK_UNKNOWN);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_STATEMENTS)->state, MONTHCHECK_DONE);
    CHECK_EQ_U64(test, list.ready, 0);
    inputs.months = NULL;
    CHECK(test, check_without(&inputs));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_STATEMENTS)->state, MONTHCHECK_UNKNOWN);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_FISCAL)->state, MONTHCHECK_UNKNOWN);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_INVOICES)->state, MONTHCHECK_DONE);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_SHIFTS)->state, MONTHCHECK_UNKNOWN);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_PAPER_INVOICES_SCANNED)->state, MONTHCHECK_UNKNOWN);
    inputs.venue = NULL;
    CHECK(test, check_without(&inputs));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_SHIFTS)->state, MONTHCHECK_UNKNOWN);
}

static void t_a_day_that_is_not_a_month_first_is_refused(ctest_t *test) {
    monthcheck_inputs inputs;
    books_month_figures figures;
    CHECK(test, world_clean_month());
    inputs = monthcheck_world_inputs();
    CHECK(test, !monthcheck_check(&inputs, world_day("2026-11-05"), world_day("2026-12-08"), &list));
    CHECK(test, !monthcheck_check(NULL, world_day("2026-11-01"), world_day("2026-12-08"), &list));
    CHECK(test, !monthcheck_check(&inputs, world_day("2026-11-01"), world_day("2026-12-08"), NULL));
    CHECK(test, !monthcheck_check(&inputs, 0, world_day("2026-12-08"), &list));
    CHECK(test, !monthcheck_figures(&inputs, world_day("2026-11-02"), &figures));
    CHECK(test, !monthcheck_figures(&inputs, world_day("2026-11-01"), NULL));
}

static void t_a_statement_gap_names_the_account_and_day(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, second_account("2026-11-17", NULL));
    CHECK_EQ_U64(test, second_statement("2026-11-17", "2026-11-25", 0, 6), 2);
    CHECK(test, check_on("2026-12-02"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_STATEMENTS)->state, MONTHCHECK_NOT_YET);
    CHECK(test, check_on("2026-12-03"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_STATEMENTS)->state, MONTHCHECK_OPEN);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_STATEMENTS)->code, MONTHCHECK_CODE_STATEMENT_GAP);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_STATEMENTS)->subject, 2);
    CHECK_EQ_I64(test, item(BOOKS_ITEM_STATEMENTS)->day, world_day("2026-11-26"));
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, list.ready, 0);
}

static void t_waivers_of_an_account_or_the_item_and_their_withdrawal(ctest_t *test) {
    int64_t decided = world_utc("2026-12-04", WORLD_NOON);
    CHECK(test, world_clean_month());
    CHECK(test, second_account("2026-11-17", NULL));
    CHECK(test, mark(BOOKS_MARK_WAIVE, 2, decided));
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_STATEMENTS)->state, MONTHCHECK_WAIVED);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_STATEMENTS)->code, MONTHCHECK_CODE_NONE);
    CHECK_EQ_U64(test, list.ready, 1);
    CHECK(test, mark(BOOKS_MARK_WITHDRAW, 2, decided + 60));
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_STATEMENTS)->state, MONTHCHECK_OPEN);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_STATEMENTS)->code, MONTHCHECK_CODE_STATEMENT_GAP);
    CHECK_EQ_I64(test, item(BOOKS_ITEM_STATEMENTS)->day, world_day("2026-11-17"));
    CHECK(test, mark(BOOKS_MARK_WAIVE, 0, decided + 120));
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_STATEMENTS)->state, MONTHCHECK_WAIVED);
}

static void t_a_statement_without_a_file_or_without_its_lines(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, second_account("2026-11-01", NULL));
    CHECK_EQ_U64(test, second_statement("2026-11-01", "2026-11-30", 0, 0), 2);
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_STATEMENTS)->code, MONTHCHECK_CODE_STATEMENT_NO_FILE);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_STATEMENTS)->count, 2);
    CHECK(test, world_clean_month());
    CHECK(test, second_account("2026-11-01", NULL));
    CHECK_EQ_U64(test, world_statement(&(world_statement_spec){.account = 2, .from = "2026-11-01", .until = "2026-11-30",
                                                               .lines = 1, .file = 9}),
                 2);
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_STATEMENTS)->code, MONTHCHECK_CODE_STATEMENT_INCOMPLETE);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_STATEMENTS)->count, 2);
}

static void t_a_balance_that_does_not_chain(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, second_account("2026-11-01", NULL));
    CHECK_EQ_U64(test, second_statement("2026-11-01", "2026-11-15", 500, 6), 2);
    CHECK_EQ_U64(test, second_statement("2026-11-16", "2026-11-30", 400, 7), 3);
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_STATEMENTS)->code, MONTHCHECK_CODE_BALANCE_BREAK);
    CHECK_EQ_I64(test, item(BOOKS_ITEM_STATEMENTS)->day, world_day("2026-11-16"));
}

static void t_an_account_closed_mid_month_must_close_at_zero(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, second_account("2026-10-01", "2026-11-15"));
    CHECK_EQ_U64(test, second_statement("2026-10-01", "2026-11-15", 700, 6), 2);
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_STATEMENTS)->code, MONTHCHECK_CODE_CLOSED_NOT_ZERO);
    CHECK_EQ_I64(test, item(BOOKS_ITEM_STATEMENTS)->amount_cents, 700);
    CHECK(test, world_check("2026-10-01", "2026-12-08", &list));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_STATEMENTS)->state, MONTHCHECK_DONE);
    CHECK(test, world_clean_month());
    CHECK(test, second_account("2026-10-01", "2026-11-15"));
    CHECK_EQ_U64(test, second_statement("2026-10-01", "2026-11-15", 0, 6), 2);
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_STATEMENTS)->state, MONTHCHECK_DONE);
}

CTEST_SUITE("monthcheck_states",
            {"a_clean_month_is_done_and_ready_from_the_eighth", t_a_clean_month_is_done_and_ready_from_the_eighth},
            {"target_days_are_days_of_the_next_month", t_target_days_are_days_of_the_next_month},
            {"a_month_before_the_first_account_is_before_the_books",
             t_a_month_before_the_first_account_is_before_the_books},
            {"a_missing_slice_makes_its_items_unknown", t_a_missing_slice_makes_its_items_unknown},
            {"a_day_that_is_not_a_month_first_is_refused", t_a_day_that_is_not_a_month_first_is_refused},
            {"a_statement_gap_names_the_account_and_day", t_a_statement_gap_names_the_account_and_day},
            {"waivers_of_an_account_or_the_item_and_their_withdrawal",
             t_waivers_of_an_account_or_the_item_and_their_withdrawal},
            {"a_statement_without_a_file_or_without_its_lines", t_a_statement_without_a_file_or_without_its_lines},
            {"a_balance_that_does_not_chain", t_a_balance_that_does_not_chain},
            {"an_account_closed_mid_month_must_close_at_zero", t_an_account_closed_mid_month_must_close_at_zero})
