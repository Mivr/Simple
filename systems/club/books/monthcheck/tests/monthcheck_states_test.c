#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/monthcheck/tests/mcfx.h"

static mcfx_world_t g_world;
static monthcheck_t g_check;

static const monthcheck_item_t *item(uint8_t kind) {
    return &g_check.items[kind - 1u];
}

static bool check_on(const char *today) {
    return mcfx_check(&g_world, "2026-11-01", today, &g_check);
}

static void t_a_clean_month_is_done_and_ready_from_the_eighth(ctest_t *test) {
    uint8_t kind;
    CHECK(test, mcfx_clean_month(&g_world));
    CHECK(test, check_on("2026-12-08"));
    for (kind = MONTHEND_ITEM_STATEMENTS; kind <= MONTHEND_ITEM_UNDOCUMENTED_REVIEWED; kind++) {
        CHECK_EQ_U64(test, item(kind)->state, MONTHCHECK_DONE);
        CHECK_EQ_U64(test, item(kind)->code, MONTHCHECK_CODE_NONE);
    }
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_PACKAGE_SENT)->state, MONTHCHECK_NOT_YET);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_PACKAGE_SENT)->code, MONTHCHECK_CODE_NOT_CONFIRMED);
    CHECK_EQ_U64(test, g_check.ready, 1);
    CHECK_EQ_U64(test, g_check.closed, 0);
    CHECK_EQ_U64(test, g_check.changed, 0);
    CHECK_EQ_I64(test, g_check.month_day, mcfx_day("2026-11-01"));
    CHECK_EQ_I64(test, g_check.close_from_day, mcfx_day("2026-12-08"));
}

static void t_target_days_are_days_of_the_next_month(ctest_t *test) {
    CHECK(test, mcfx_clean_month(&g_world));
    CHECK(test, check_on("2026-12-07"));
    CHECK_EQ_U64(test, g_check.ready, 0);
    CHECK_EQ_I64(test, item(MONTHEND_ITEM_STATEMENTS)->target_day, mcfx_day("2026-12-03"));
    CHECK_EQ_I64(test, item(MONTHEND_ITEM_FISCAL)->target_day, mcfx_day("2026-12-08"));
    CHECK_EQ_I64(test, item(MONTHEND_ITEM_INVOICES)->target_day, mcfx_day("2026-12-05"));
    CHECK_EQ_I64(test, item(MONTHEND_ITEM_BANK_MATCHED)->target_day, mcfx_day("2026-12-09"));
    CHECK_EQ_I64(test, item(MONTHEND_ITEM_CASH)->target_day, mcfx_day("2026-12-09"));
    CHECK_EQ_I64(test, item(MONTHEND_ITEM_SHIFTS)->target_day, mcfx_day("2026-12-05"));
    CHECK_EQ_I64(test, item(MONTHEND_ITEM_PAPER_INVOICES_SCANNED)->target_day, mcfx_day("2026-12-05"));
    CHECK_EQ_I64(test, item(MONTHEND_ITEM_UNDOCUMENTED_REVIEWED)->target_day, mcfx_day("2026-12-09"));
    CHECK_EQ_I64(test, item(MONTHEND_ITEM_PACKAGE_SENT)->target_day, mcfx_day("2026-12-10"));
}

static void t_a_month_before_the_first_account_is_before_the_books(ctest_t *test) {
    monthcheck_inputs_t inputs;
    uint8_t kind;
    CHECK(test, mcfx_clean_month(&g_world));
    inputs = mcfx_inputs(&g_world);
    CHECK_EQ_I64(test, monthcheck_first_month(&inputs), mcfx_day("2026-10-01"));
    CHECK(test, mcfx_check(&g_world, "2026-09-01", "2026-12-08", &g_check));
    for (kind = MONTHEND_ITEM_STATEMENTS; kind <= MONTHEND_ITEM_PACKAGE_SENT; kind++) {
        CHECK_EQ_U64(test, item(kind)->state, MONTHCHECK_BEFORE_BOOKS);
    }
    CHECK_EQ_U64(test, g_check.ready, 0);
    inputs.bankbook = NULL;
    CHECK_EQ_I64(test, monthcheck_first_month(&inputs), 0);
    CHECK_EQ_I64(test, monthcheck_first_month(NULL), 0);
}

static void t_a_missing_slice_makes_its_items_unknown(ctest_t *test) {
    monthcheck_inputs_t inputs;
    monthend_figures_t figures;
    CHECK(test, mcfx_clean_month(&g_world));
    inputs = mcfx_inputs(&g_world);
    inputs.recon = NULL;
    CHECK(test, monthcheck_check(&inputs, mcfx_day("2026-11-01"), mcfx_day("2026-12-08"), &g_check));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_BANK_MATCHED)->state, MONTHCHECK_UNKNOWN);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_CASH)->state, MONTHCHECK_UNKNOWN);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_STATEMENTS)->state, MONTHCHECK_DONE);
    CHECK_EQ_U64(test, g_check.ready, 0);
    CHECK(test, !monthcheck_figures(&inputs, mcfx_day("2026-11-01"), &figures));
    inputs = mcfx_inputs(&g_world);
    inputs.monthend = NULL;
    CHECK(test, monthcheck_check(&inputs, mcfx_day("2026-11-01"), mcfx_day("2026-12-08"), &g_check));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_STATEMENTS)->state, MONTHCHECK_UNKNOWN);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_FISCAL)->state, MONTHCHECK_UNKNOWN);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_INVOICES)->state, MONTHCHECK_DONE);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_SHIFTS)->state, MONTHCHECK_UNKNOWN);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_PAPER_INVOICES_SCANNED)->state, MONTHCHECK_UNKNOWN);
    inputs = mcfx_inputs(&g_world);
    inputs.calendar = NULL;
    CHECK(test, monthcheck_check(&inputs, mcfx_day("2026-11-01"), mcfx_day("2026-12-08"), &g_check));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_SHIFTS)->state, MONTHCHECK_UNKNOWN);
}

static void t_a_day_that_is_not_a_month_first_is_refused(ctest_t *test) {
    monthcheck_inputs_t inputs;
    monthend_figures_t figures;
    CHECK(test, mcfx_clean_month(&g_world));
    inputs = mcfx_inputs(&g_world);
    CHECK(test, !monthcheck_check(&inputs, mcfx_day("2026-11-05"), mcfx_day("2026-12-08"), &g_check));
    CHECK(test, !monthcheck_check(NULL, mcfx_day("2026-11-01"), mcfx_day("2026-12-08"), &g_check));
    CHECK(test, !monthcheck_check(&inputs, mcfx_day("2026-11-01"), mcfx_day("2026-12-08"), NULL));
    CHECK(test, !monthcheck_check(&inputs, 0, mcfx_day("2026-12-08"), &g_check));
    CHECK(test, !monthcheck_figures(&inputs, mcfx_day("2026-11-02"), &figures));
    CHECK(test, !monthcheck_figures(&inputs, mcfx_day("2026-11-01"), NULL));
}

static bool second_account(const char *opened, const char *closed) {
    return mcfx_account(&g_world, "wallet-eur", MCFX_EUR, opened, closed) == 2;
}

static void t_a_statement_gap_names_the_account_and_day(ctest_t *test) {
    CHECK(test, mcfx_clean_month(&g_world));
    CHECK(test, second_account("2026-11-17", NULL));
    CHECK_EQ_U64(test, mcfx_statement(&g_world, 2, "2026-11-17", "2026-11-25", 0, 0, 0, 6), 2);
    CHECK(test, check_on("2026-12-02"));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_STATEMENTS)->state, MONTHCHECK_NOT_YET);
    CHECK(test, check_on("2026-12-03"));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_STATEMENTS)->state, MONTHCHECK_OPEN);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_STATEMENTS)->code, MONTHCHECK_CODE_STATEMENT_GAP);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_STATEMENTS)->subject, 2);
    CHECK_EQ_I64(test, item(MONTHEND_ITEM_STATEMENTS)->day, mcfx_day("2026-11-26"));
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, g_check.ready, 0);
}

static void t_waivers_of_an_account_or_the_item_and_their_withdrawal(ctest_t *test) {
    int64_t decided = mcfx_utc("2026-12-04", MCFX_NOON);
    CHECK(test, mcfx_clean_month(&g_world));
    CHECK(test, second_account("2026-11-17", NULL));
    CHECK(test, mcfx_mark(&g_world, "2026-11-01", MONTHEND_ITEM_STATEMENTS, MONTHEND_WAIVE, 2, 0, decided));
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_STATEMENTS)->state, MONTHCHECK_WAIVED);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_STATEMENTS)->code, MONTHCHECK_CODE_NONE);
    CHECK_EQ_U64(test, g_check.ready, 1);
    CHECK(test, mcfx_mark(&g_world, "2026-11-01", MONTHEND_ITEM_STATEMENTS, MONTHEND_WITHDRAW, 2, 0, decided + 60));
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_STATEMENTS)->state, MONTHCHECK_OPEN);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_STATEMENTS)->code, MONTHCHECK_CODE_STATEMENT_GAP);
    CHECK_EQ_I64(test, item(MONTHEND_ITEM_STATEMENTS)->day, mcfx_day("2026-11-17"));
    CHECK(test, mcfx_mark(&g_world, "2026-11-01", MONTHEND_ITEM_STATEMENTS, MONTHEND_WAIVE, 0, 0, decided + 120));
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_STATEMENTS)->state, MONTHCHECK_WAIVED);
}

static void t_a_statement_without_a_file_or_without_its_lines(ctest_t *test) {
    CHECK(test, mcfx_clean_month(&g_world));
    CHECK(test, second_account("2026-11-01", NULL));
    CHECK_EQ_U64(test, mcfx_statement(&g_world, 2, "2026-11-01", "2026-11-30", 0, 0, 0, 0), 2);
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_STATEMENTS)->code, MONTHCHECK_CODE_STATEMENT_NO_FILE);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_STATEMENTS)->count, 2);
    CHECK(test, mcfx_clean_month(&g_world));
    CHECK(test, second_account("2026-11-01", NULL));
    CHECK_EQ_U64(test, mcfx_statement(&g_world, 2, "2026-11-01", "2026-11-30", 0, 0, 1, 9), 2);
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_STATEMENTS)->code, MONTHCHECK_CODE_STATEMENT_INCOMPLETE);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_STATEMENTS)->count, 2);
}

static void t_a_balance_that_does_not_chain(ctest_t *test) {
    CHECK(test, mcfx_clean_month(&g_world));
    CHECK(test, second_account("2026-11-01", NULL));
    CHECK_EQ_U64(test, mcfx_statement(&g_world, 2, "2026-11-01", "2026-11-15", 500, 500, 0, 6), 2);
    CHECK_EQ_U64(test, mcfx_statement(&g_world, 2, "2026-11-16", "2026-11-30", 400, 400, 0, 7), 3);
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_STATEMENTS)->code, MONTHCHECK_CODE_BALANCE_BREAK);
    CHECK_EQ_I64(test, item(MONTHEND_ITEM_STATEMENTS)->day, mcfx_day("2026-11-16"));
}

static void t_an_account_closed_mid_month_must_close_at_zero(ctest_t *test) {
    CHECK(test, mcfx_clean_month(&g_world));
    CHECK(test, second_account("2026-10-01", "2026-11-15"));
    CHECK_EQ_U64(test, mcfx_statement(&g_world, 2, "2026-10-01", "2026-11-15", 700, 700, 0, 6), 2);
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_STATEMENTS)->code, MONTHCHECK_CODE_CLOSED_NOT_ZERO);
    CHECK_EQ_I64(test, item(MONTHEND_ITEM_STATEMENTS)->amount_cents, 700);
    CHECK(test, mcfx_check(&g_world, "2026-10-01", "2026-12-08", &g_check));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_STATEMENTS)->state, MONTHCHECK_DONE);
    CHECK(test, mcfx_clean_month(&g_world));
    CHECK(test, second_account("2026-10-01", "2026-11-15"));
    CHECK_EQ_U64(test, mcfx_statement(&g_world, 2, "2026-10-01", "2026-11-15", 0, 0, 0, 6), 2);
    CHECK(test, check_on("2026-12-08"));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_STATEMENTS)->state, MONTHCHECK_DONE);
}

CTEST_SUITE("monthcheck_states", {"a_clean_month_is_done_and_ready_from_the_eighth",
                                  t_a_clean_month_is_done_and_ready_from_the_eighth},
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
