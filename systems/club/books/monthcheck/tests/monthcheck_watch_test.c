#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/monthcheck/tests/mcfx.h"

static mcfx_world_t g_world;
static mcfx_raise_t g_raises[MCFX_RAISES_CAP];

static void month_bytes(uint8_t *out, const char *month) {
    uint32_t bits = (uint32_t)mcfx_day(month);
    out[0] = (uint8_t)bits;
    out[1] = (uint8_t)(bits >> 8);
    out[2] = (uint8_t)(bits >> 16);
    out[3] = (uint8_t)(bits >> 24);
}

static size_t tick(const char *day, int32_t second_of_day) {
    memset(g_raises, 0, sizeof g_raises);
    return mcfx_tick(&g_world, mcfx_utc(day, second_of_day), g_raises);
}

static bool troubled_world(void) {
    int64_t october_close = mcfx_utc("2026-11-09", MCFX_NOON);
    return mcfx_clean_month(&g_world) && mcfx_account(&g_world, "wallet-eur", MCFX_EUR, "2026-10-01", NULL) == 2 &&
           mcfx_statement(&g_world, 2, "2026-10-01", "2026-10-31", 0, 0, 0, 6) == 2 &&
           mcfx_device(&g_world, SALES_REG_DOOR, FISCAL_MIRROR_POS, "2026-01-01") == 2 &&
           mcfx_line(&g_world, 2, 2, "2026-11-25", -3000) == 3 &&
           mcfx_cash(&g_world, "2026-11-26", LEDGER_OUT, 450) == 3 &&
           mcfx_close(&g_world, "2026-10-01", october_close) && mcfx_cash(&g_world, "2026-10-20", LEDGER_IN, 700) == 4;
}

static void check_raise(ctest_t *test, uint16_t kind, const uint8_t subject[CLUB_ID_BYTES], const char *title) {
    CHECK_EQ_U64(test, g_raises[0].kind, kind);
    CHECK_EQ_MEM(test, g_raises[0].subject, CLUB_ID_BYTES, subject, CLUB_ID_BYTES);
    CHECK_EQ_STR(test, g_raises[0].title, title);
}

static void t_each_kind_is_raised_once_in_order_one_per_tick(ctest_t *test) {
    uint8_t subject[CLUB_ID_BYTES];
    CHECK(test, troubled_world());
    CHECK_EQ_U64(test, tick("2026-12-11", MCFX_NOON), 1);
    memset(subject, 0, sizeof subject);
    subject[0] = 2;
    month_bytes(subject + 1, "2026-11-01");
    check_raise(test, NOTIFY_KIND_STATEMENT_MISSING, subject, "Statement 2 2026-11");
    CHECK_EQ_U64(test, g_raises[0].raised_utc, (uint64_t)mcfx_utc("2026-12-11", MCFX_NOON));
    CHECK_EQ_U64(test, tick("2026-12-11", MCFX_NOON + 1), 1);
    check_raise(test, NOTIFY_KIND_FISCAL_MISSING, subject, "Fiscal 2 2026-11");
    CHECK_EQ_U64(test, tick("2026-12-11", MCFX_NOON + 2), 1);
    memset(subject, 0, sizeof subject);
    month_bytes(subject, "2026-11-01");
    check_raise(test, NOTIFY_KIND_UNMATCHED, subject, "Unmatched money 2026-11");
    CHECK_EQ_I64(test, g_raises[0].amount_cents, 3000 + 450);
    CHECK_EQ_U64(test, tick("2026-12-11", MCFX_NOON + 3), 1);
    check_raise(test, NOTIFY_KIND_MONTH_OPEN, subject, "Month 2026-11 not closed");
    CHECK_EQ_U64(test, tick("2026-12-11", MCFX_NOON + 4), 1);
    month_bytes(subject, "2026-10-01");
    subject[4] = 1;
    check_raise(test, NOTIFY_KIND_CLOSED_CHANGED, subject, "Closed month 2026-10 changed");
    CHECK_EQ_U64(test, strlen(g_raises[0].title), 28);
    CHECK_EQ_U64(test, tick("2026-12-11", MCFX_NOON + 5), 0);
    CHECK_EQ_U64(test, tick("2026-12-20", MCFX_NOON), 0);
    CHECK_EQ_U64(test, notify_count(&g_world.notify), 5);
}

static void t_nothing_is_raised_before_its_day(ctest_t *test) {
    CHECK(test, troubled_world());
    CHECK_EQ_U64(test, tick("2026-12-01", MCFX_NOON), 1);
    CHECK_EQ_U64(test, g_raises[0].kind, NOTIFY_KIND_CLOSED_CHANGED);
    CHECK_EQ_U64(test, tick("2026-12-02", 86399), 0);
    CHECK_EQ_U64(test, tick("2026-12-03", 0), 1);
    CHECK_EQ_U64(test, g_raises[0].kind, NOTIFY_KIND_STATEMENT_MISSING);
    CHECK_EQ_U64(test, tick("2026-12-07", 86399), 0);
    CHECK_EQ_U64(test, tick("2026-12-08", 0), 1);
    CHECK_EQ_U64(test, g_raises[0].kind, NOTIFY_KIND_FISCAL_MISSING);
    CHECK_EQ_U64(test, tick("2026-12-08", 86399), 0);
    CHECK_EQ_U64(test, tick("2026-12-09", 0), 1);
    CHECK_EQ_U64(test, g_raises[0].kind, NOTIFY_KIND_UNMATCHED);
    CHECK_EQ_U64(test, tick("2026-12-10", 86399), 0);
    CHECK_EQ_U64(test, tick("2026-12-11", 0), 1);
    CHECK_EQ_U64(test, g_raises[0].kind, NOTIFY_KIND_MONTH_OPEN);
    CHECK_EQ_U64(test, tick("2026-12-11", 1), 0);
}

static void t_nothing_is_raised_for_a_clean_closed_month(ctest_t *test) {
    CHECK(test, mcfx_clean_month(&g_world));
    CHECK(test, mcfx_close(&g_world, "2026-11-01", mcfx_utc("2026-12-09", MCFX_NOON)));
    CHECK_EQ_U64(test, tick("2026-12-03", MCFX_NOON), 0);
    CHECK_EQ_U64(test, tick("2026-12-11", MCFX_NOON), 0);
    CHECK_EQ_U64(test, tick("2027-01-02", MCFX_NOON), 0);
    CHECK_EQ_U64(test, notify_count(&g_world.notify), 0);
}

static void t_waived_subjects_raise_nothing(ctest_t *test) {
    int64_t decided = mcfx_utc("2026-12-02", MCFX_NOON);
    CHECK(test, troubled_world());
    CHECK(test, mcfx_mark(&g_world, "2026-11-01", MONTHEND_ITEM_STATEMENTS, MONTHEND_WAIVE, 2, 0, decided));
    CHECK(test, mcfx_mark(&g_world, "2026-11-01", MONTHEND_ITEM_FISCAL, MONTHEND_WAIVE, 2, 0, decided));
    CHECK(test, mcfx_mark(&g_world, "2026-11-01", MONTHEND_ITEM_BANK_MATCHED, MONTHEND_WAIVE, 0, 0, decided));
    CHECK(test, mcfx_mark(&g_world, "2026-11-01", MONTHEND_ITEM_CASH, MONTHEND_WAIVE, 0, 0, decided));
    CHECK_EQ_U64(test, tick("2026-12-10", MCFX_NOON), 1);
    CHECK_EQ_U64(test, g_raises[0].kind, NOTIFY_KIND_CLOSED_CHANGED);
    CHECK_EQ_U64(test, tick("2026-12-10", MCFX_NOON + 1), 0);
}

static void t_a_month_closed_again_is_a_new_subject(ctest_t *test) {
    CHECK(test, troubled_world());
    CHECK_EQ_U64(test, tick("2026-12-01", MCFX_NOON), 1);
    CHECK_EQ_U64(test, g_raises[0].subject[4], 1);
    CHECK(test, mcfx_reopen(&g_world, "2026-10-01", mcfx_utc("2026-12-01", MCFX_NOON + 60)));
    CHECK_EQ_U64(test, tick("2026-12-01", MCFX_NOON + 120), 0);
    CHECK(test, mcfx_close(&g_world, "2026-10-01", mcfx_utc("2026-12-01", MCFX_NOON + 180)));
    CHECK_EQ_U64(test, tick("2026-12-01", MCFX_NOON + 240), 0);
    CHECK(test, mcfx_cash(&g_world, "2026-10-21", LEDGER_IN, 300) == 5);
    CHECK_EQ_U64(test, tick("2026-12-01", MCFX_NOON + 300), 1);
    CHECK_EQ_U64(test, g_raises[0].kind, NOTIFY_KIND_CLOSED_CHANGED);
    CHECK_EQ_U64(test, g_raises[0].subject[4], 2);
}

static void t_months_before_the_books_are_ignored(ctest_t *test) {
    mcfx_reset(&g_world);
    CHECK(test, mcfx_account(&g_world, "main-eur", MCFX_EUR, "2027-01-01", NULL) == 1);
    CHECK_EQ_U64(test, tick("2026-12-20", MCFX_NOON), 0);
    CHECK_EQ_U64(test, tick("0", MCFX_NOON), 0);
}

CTEST_SUITE("monthcheck_watch",
            {"each_kind_is_raised_once_in_order_one_per_tick", t_each_kind_is_raised_once_in_order_one_per_tick},
            {"nothing_is_raised_before_its_day", t_nothing_is_raised_before_its_day},
            {"nothing_is_raised_for_a_clean_closed_month", t_nothing_is_raised_for_a_clean_closed_month},
            {"waived_subjects_raise_nothing", t_waived_subjects_raise_nothing},
            {"a_month_closed_again_is_a_new_subject", t_a_month_closed_again_is_a_new_subject},
            {"months_before_the_books_are_ignored", t_months_before_the_books_are_ignored})
