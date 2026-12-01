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

static void t_a_night_with_receipts_and_nobody_on_shift(ctest_t *test) {
    CHECK(test, mcfx_clean_month(&g_world));
    CHECK(test, mcfx_receipt(&g_world, "2026-11-21", SALES_REG_DOOR, 1500, 0, 0));
    CHECK(test, mcfx_shift(&g_world, "2026-11-21", 1, 0, SHIFTS_ROW_TIMES_FIXED, 0));
    CHECK(test, check_on("2026-12-04"));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_SHIFTS)->state, MONTHCHECK_NOT_YET);
    CHECK(test, check_on("2026-12-05"));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_SHIFTS)->state, MONTHCHECK_OPEN);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_SHIFTS)->code, MONTHCHECK_CODE_NIGHT_UNSTAFFED);
    CHECK_EQ_I64(test, item(MONTHEND_ITEM_SHIFTS)->day, mcfx_day("2026-11-21"));
    CHECK(test, mcfx_shift(&g_world, "2026-11-21", 2, MCFX_PERSON + 1u, SHIFTS_ROW_TIMES_FIXED, 6000));
    CHECK(test, check_on("2026-12-05"));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_SHIFTS)->state, MONTHCHECK_DONE);
}

static void t_shifts_without_fixed_times(ctest_t *test) {
    CHECK(test, mcfx_clean_month(&g_world));
    CHECK(test, mcfx_shift(&g_world, "2026-11-07", 1, MCFX_PERSON, 0, 5000));
    CHECK(test, mcfx_shift(&g_world, "2026-11-28", 1, MCFX_PERSON, 0, 5000));
    CHECK(test, mcfx_shift(&g_world, "2026-11-28", 2, MCFX_PERSON + 2u, SHIFTS_ROW_TIMES_FIXED, 5000));
    CHECK(test, check_on("2026-12-05"));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_SHIFTS)->code, MONTHCHECK_CODE_TIMES_NOT_FIXED);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_SHIFTS)->count, 2);
    CHECK_EQ_I64(test, item(MONTHEND_ITEM_SHIFTS)->day, mcfx_day("2026-11-07"));
}

static void t_the_persons_items_need_a_live_confirmation(ctest_t *test) {
    int64_t decided = mcfx_utc("2026-12-05", MCFX_NOON);
    CHECK(test, mcfx_clean_month(&g_world));
    CHECK(test, mcfx_mark(&g_world, "2026-11-01", MONTHEND_ITEM_PAPER_INVOICES_SCANNED, MONTHEND_WITHDRAW, 0, 0,
                          decided));
    CHECK(test, check_on("2026-12-04"));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_PAPER_INVOICES_SCANNED)->state, MONTHCHECK_NOT_YET);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_PAPER_INVOICES_SCANNED)->code, MONTHCHECK_CODE_NOT_CONFIRMED);
    CHECK(test, check_on("2026-12-05"));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_PAPER_INVOICES_SCANNED)->state, MONTHCHECK_OPEN);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_UNDOCUMENTED_REVIEWED)->state, MONTHCHECK_DONE);
    CHECK_EQ_U64(test, g_check.ready, 0);
}

static void t_the_package_is_confirmed_after_the_last_close(ctest_t *test) {
    CHECK(test, mcfx_clean_month(&g_world));
    CHECK(test, mcfx_mark(&g_world, "2026-11-01", MONTHEND_ITEM_PACKAGE_SENT, MONTHEND_CONFIRM, 0, 0,
                          mcfx_utc("2026-12-08", MCFX_NOON)));
    CHECK(test, check_on("2026-12-11"));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_PACKAGE_SENT)->state, MONTHCHECK_OPEN);
    CHECK(test, mcfx_close(&g_world, "2026-11-01", mcfx_utc("2026-12-09", MCFX_NOON)));
    CHECK(test, check_on("2026-12-11"));
    CHECK_EQ_U64(test, g_check.closed, 1);
    CHECK_EQ_U64(test, g_check.ready, 0);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_PACKAGE_SENT)->state, MONTHCHECK_OPEN);
    CHECK(test, mcfx_mark(&g_world, "2026-11-01", MONTHEND_ITEM_PACKAGE_SENT, MONTHEND_CONFIRM, 0, 0,
                          mcfx_utc("2026-12-10", MCFX_NOON)));
    CHECK(test, check_on("2026-12-11"));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_PACKAGE_SENT)->state, MONTHCHECK_DONE);
    CHECK(test, mcfx_reopen(&g_world, "2026-11-01", mcfx_utc("2026-12-12", MCFX_NOON)));
    CHECK(test, check_on("2026-12-12"));
    CHECK_EQ_U64(test, g_check.closed, 0);
    CHECK_EQ_U64(test, g_check.ready, 1);
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_PACKAGE_SENT)->state, MONTHCHECK_OPEN);
    CHECK(test, mcfx_close(&g_world, "2026-11-01", mcfx_utc("2026-12-13", MCFX_NOON)));
    CHECK(test, check_on("2026-12-13"));
    CHECK_EQ_U64(test, item(MONTHEND_ITEM_PACKAGE_SENT)->state, MONTHCHECK_OPEN);
}

static void t_a_closed_month_changes_with_its_outside_figures(ctest_t *test) {
    CHECK(test, mcfx_clean_month(&g_world));
    CHECK(test, mcfx_close(&g_world, "2026-11-01", mcfx_utc("2026-12-09", MCFX_NOON)));
    CHECK(test, check_on("2026-12-10"));
    CHECK_EQ_U64(test, g_check.changed, 0);
    CHECK(test, mcfx_cash(&g_world, "2026-11-22", LEDGER_IN, 700) == 3);
    CHECK(test, check_on("2026-12-10"));
    CHECK_EQ_U64(test, g_check.changed, 1);
    CHECK(test, mcfx_clean_month(&g_world));
    CHECK(test, mcfx_close(&g_world, "2026-11-01", mcfx_utc("2026-12-09", MCFX_NOON)));
    CHECK(test,
          mcfx_shift(&g_world, "2026-11-14", 1, MCFX_PERSON, SHIFTS_ROW_TIMES_FIXED | SHIFTS_ROW_PAY_FIXED, 9000));
    CHECK(test, check_on("2026-12-10"));
    CHECK_EQ_U64(test, g_check.changed, 1);
    CHECK(test, mcfx_clean_month(&g_world));
    CHECK(test, mcfx_close(&g_world, "2026-11-01", mcfx_utc("2026-12-09", MCFX_NOON)));
    CHECK(test, mcfx_receipt(&g_world, "2026-11-30", SALES_REG_BAR, 400, 0, 0));
    CHECK(test, check_on("2026-12-10"));
    CHECK_EQ_U64(test, g_check.changed, 1);
}

static void t_an_open_month_is_never_changed(ctest_t *test) {
    CHECK(test, mcfx_clean_month(&g_world));
    CHECK(test, mcfx_cash(&g_world, "2026-11-22", LEDGER_IN, 700) == 3);
    CHECK(test, check_on("2026-12-10"));
    CHECK_EQ_U64(test, g_check.closed, 0);
    CHECK_EQ_U64(test, g_check.changed, 0);
}

CTEST_SUITE("monthcheck_people",
            {"a_night_with_receipts_and_nobody_on_shift", t_a_night_with_receipts_and_nobody_on_shift},
            {"shifts_without_fixed_times", t_shifts_without_fixed_times},
            {"the_persons_items_need_a_live_confirmation", t_the_persons_items_need_a_live_confirmation},
            {"the_package_is_confirmed_after_the_last_close", t_the_package_is_confirmed_after_the_last_close},
            {"a_closed_month_changes_with_its_outside_figures", t_a_closed_month_changes_with_its_outside_figures},
            {"an_open_month_is_never_changed", t_an_open_month_is_never_changed})
