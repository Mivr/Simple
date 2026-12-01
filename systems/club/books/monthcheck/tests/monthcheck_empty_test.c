#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/monthcheck/tests/mcfx.h"

static mcfx_world_t g_world;
static monthcheck_t g_check;
static mcfx_raise_t g_raises[MCFX_RAISES_CAP];

static const monthcheck_item_t *item(uint8_t kind) {
    return &g_check.items[kind - 1u];
}

static bool check_november(void) {
    return mcfx_check(&g_world, "2026-11-01", "2026-12-09", &g_check);
}

static void expect_not_set_up(ctest_t *test, uint8_t kind, uint8_t code) {
    CHECK_EQ_U64(test, item(kind)->state, MONTHCHECK_OPEN);
    CHECK_EQ_U64(test, item(kind)->code, code);
    CHECK_EQ_I64(test, item(kind)->day, mcfx_day("2026-11-01"));
    CHECK_EQ_U64(test, item(kind)->subject, 0);
}

static bool covered_account(const char *opened, const char *closed, const char *last_day) {
    return mcfx_account(&g_world, "main-eur", MCFX_EUR, opened, closed) == 1 &&
           mcfx_statement(&g_world, 1, opened, last_day, 0, 0, 0, 5) == 1;
}

static bool reported_device(void) {
    const int64_t payments[FISCAL_AMOUNTS] = {10000, 20000, 0, 30000, 0};
    const int64_t vat[FISCAL_AMOUNTS] = {0, 30000, 0, 0, 5000};
    return mcfx_device(&g_world, SALES_REG_BAR, FISCAL_MIRROR_POS, "2026-01-01") == 1 &&
           mcfx_receipt(&g_world, "2026-11-14", SALES_REG_BAR, 10000, 20000, 0) &&
           mcfx_report(&g_world, 1, FISCAL_REPORT_PAYMENTS, FISCAL_SOURCE_PRINTED, "2026-11-01", payments, 11) &&
           mcfx_report(&g_world, 1, FISCAL_REPORT_VAT, FISCAL_SOURCE_PRINTED, "2026-11-01", vat, 12);
}

static void t_a_month_with_nothing_registered_is_not_done(ctest_t *test) {
    mcfx_reset(&g_world);
    CHECK(test, check_november());
    expect_not_set_up(test, MONTHEND_ITEM_STATEMENTS, MONTHCHECK_CODE_NO_ACCOUNT);
    expect_not_set_up(test, MONTHEND_ITEM_FISCAL, MONTHCHECK_CODE_NO_DEVICE);
    expect_not_set_up(test, MONTHEND_ITEM_BANK_MATCHED, MONTHCHECK_CODE_NO_ACCOUNT);
    expect_not_set_up(test, MONTHEND_ITEM_SHIFTS, MONTHCHECK_CODE_NO_SHIFT);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_INVOICES)->state, MONTHCHECK_DONE);
    CHECK_EQ_U64(test, g_check.ready, 0);
    CHECK(test, mcfx_check(&g_world, "2026-11-01", "2026-12-02", &g_check));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_STATEMENTS)->state, MONTHCHECK_NOT_YET);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_STATEMENTS)->code, MONTHCHECK_CODE_NO_ACCOUNT);
}

static void t_an_account_in_the_month_makes_statements_and_matching_done(ctest_t *test) {
    mcfx_reset(&g_world);
    CHECK(test, covered_account("2026-10-01", NULL, "2026-11-30"));
    CHECK(test, check_november());
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_STATEMENTS)->state, MONTHCHECK_DONE);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_BANK_MATCHED)->state, MONTHCHECK_DONE);
    expect_not_set_up(test, MONTHEND_ITEM_FISCAL, MONTHCHECK_CODE_NO_DEVICE);
}

static void t_an_account_closed_before_the_month_counts_as_none(ctest_t *test) {
    mcfx_reset(&g_world);
    CHECK(test, covered_account("2026-10-01", "2026-10-20", "2026-10-20"));
    CHECK(test, mcfx_check(&g_world, "2026-10-01", "2026-12-08", &g_check));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_STATEMENTS)->state, MONTHCHECK_DONE);
    CHECK(test, check_november());
    expect_not_set_up(test, MONTHEND_ITEM_STATEMENTS, MONTHCHECK_CODE_NO_ACCOUNT);
    expect_not_set_up(test, MONTHEND_ITEM_BANK_MATCHED, MONTHCHECK_CODE_NO_ACCOUNT);
}

static void t_a_device_active_in_the_month_makes_fiscal_checkable(ctest_t *test) {
    mcfx_reset(&g_world);
    CHECK_EQ_U64(test, mcfx_device(&g_world, SALES_REG_BAR, FISCAL_MIRROR_POS, "2026-12-01"), 1);
    CHECK(test, check_november());
    expect_not_set_up(test, MONTHEND_ITEM_FISCAL, MONTHCHECK_CODE_NO_DEVICE);
    mcfx_reset(&g_world);
    CHECK_EQ_U64(test, mcfx_device(&g_world, SALES_REG_BAR, FISCAL_MIRROR_POS, "2026-01-01"), 1);
    CHECK(test, check_november());
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_FISCAL)->code, MONTHCHECK_CODE_REPORT_MISSING);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_FISCAL)->subject, 1);
    mcfx_reset(&g_world);
    CHECK(test, reported_device());
    CHECK(test, check_november());
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_FISCAL)->state, MONTHCHECK_DONE);
}

static void t_a_shift_with_a_person_makes_shifts_done(ctest_t *test) {
    mcfx_reset(&g_world);
    CHECK(test, mcfx_shift(&g_world, "2026-11-14", 1, 0, SHIFTS_ROW_TIMES_FIXED, 0));
    CHECK(test, check_november());
    expect_not_set_up(test, MONTHEND_ITEM_SHIFTS, MONTHCHECK_CODE_NO_SHIFT);
    mcfx_reset(&g_world);
    CHECK(test, mcfx_shift(&g_world, "2026-11-14", 1, MCFX_PERSON, SHIFTS_ROW_TIMES_FIXED | SHIFTS_ROW_PAY_FIXED, 8000));
    CHECK(test, check_november());
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_SHIFTS)->state, MONTHCHECK_DONE);
}

static void t_a_waiver_settles_a_step_with_nothing_registered(ctest_t *test) {
    int64_t decided = mcfx_utc("2026-12-04", MCFX_NOON);
    mcfx_reset(&g_world);
    CHECK(test, mcfx_mark(&g_world, "2026-11-01", MONTHEND_ITEM_FISCAL, MONTHEND_WAIVE, 0, 0, decided));
    CHECK(test, mcfx_mark(&g_world, "2026-11-01", MONTHEND_ITEM_SHIFTS, MONTHEND_WAIVE, 0, 0, decided));
    CHECK(test, check_november());
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_FISCAL)->state, MONTHCHECK_WAIVED);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_FISCAL)->code, MONTHCHECK_CODE_NONE);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_SHIFTS)->state, MONTHCHECK_WAIVED);
    expect_not_set_up(test, MONTHEND_ITEM_STATEMENTS, MONTHCHECK_CODE_NO_ACCOUNT);
}

static size_t tick(const char *day) {
    memset(g_raises, 0, sizeof g_raises);
    return mcfx_tick(&g_world, mcfx_utc(day, MCFX_NOON), g_raises);
}

static void t_the_watch_raises_no_unmatched_money_without_an_account(ctest_t *test) {
    mcfx_reset(&g_world);
    CHECK(test, mcfx_count(&g_world, "2026-11-30"));
    CHECK_EQ_U64(test, tick("2026-12-10"), 0);
    CHECK_EQ_U64(test, tick("2026-12-11"), 1);
    CHECK_EQ_U64(test, g_raises[0].kind, NOTIFY_KIND_MONTH_OPEN);
    CHECK(test, mcfx_cash(&g_world, "2026-11-20", LEDGER_OUT, 300) == 1);
    CHECK_EQ_U64(test, tick("2026-12-12"), 1);
    CHECK_EQ_U64(test, g_raises[0].kind, NOTIFY_KIND_UNMATCHED);
}

CTEST_SUITE("monthcheck_empty",
            {"a_month_with_nothing_registered_is_not_done", t_a_month_with_nothing_registered_is_not_done},
            {"an_account_in_the_month_makes_statements_and_matching_done",
             t_an_account_in_the_month_makes_statements_and_matching_done},
            {"an_account_closed_before_the_month_counts_as_none", t_an_account_closed_before_the_month_counts_as_none},
            {"a_device_active_in_the_month_makes_fiscal_checkable",
             t_a_device_active_in_the_month_makes_fiscal_checkable},
            {"a_shift_with_a_person_makes_shifts_done", t_a_shift_with_a_person_makes_shifts_done},
            {"a_waiver_settles_a_step_with_nothing_registered", t_a_waiver_settles_a_step_with_nothing_registered},
            {"the_watch_raises_no_unmatched_money_without_an_account",
             t_the_watch_raises_no_unmatched_money_without_an_account})
