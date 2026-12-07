#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/monthcheck/tests/monthcheck_world.h"

static world_raise raise;

static void month_bytes(uint8_t *subject, const char *month) {
    uint32_t bits = (uint32_t)world_day(month);
    for (uint32_t index = 0; index < 4; index++) subject[index] = (uint8_t)(bits >> (8u * index));
}

static uint32_t tick(const char *day, int32_t second_of_day) {
    return world_tick(world_utc(day, second_of_day), &raise);
}

static bool troubled_world(void) {
    int64_t october_close = world_utc("2026-11-09", WORLD_NOON);
    return world_clean_month() && world_account("2026-10-01", NULL) == 2 &&
           world_statement(&(world_statement_spec){.account = 2, .from = "2026-10-01", .until = "2026-10-31",
                                                   .file = 6}) == 2 &&
           world_device(BOOKS_REGISTER_DOOR, BOOKS_MIRROR_POS, "2026-01-01") == 2 &&
           monthcheck_world_line(2, 2, "2026-11-25", -3000) == 3 && monthcheck_world_cash("2026-11-26", LEDGER_SHARED_OUT, 450) == 3 &&
           world_close("2026-10-01", october_close) && monthcheck_world_cash("2026-10-20", LEDGER_SHARED_IN, 700) == 4;
}

static void check_raise(ctest_t *test, uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES], const char *title) {
    CHECK_EQ_U64(test, raise.kind, kind);
    CHECK_EQ_MEM(test, raise.subject, BOOKS_SUBJECT_BYTES, subject, BOOKS_SUBJECT_BYTES);
    CHECK_EQ_STR(test, raise.title, title);
}

static void t_each_kind_is_raised_once_in_order_one_per_tick(ctest_t *test) {
    uint8_t subject[BOOKS_SUBJECT_BYTES] = {0};
    CHECK(test, troubled_world());
    CHECK_EQ_U64(test, tick("2026-12-11", WORLD_NOON), 1);
    subject[0] = 2;
    month_bytes(subject + 1, "2026-11-01");
    check_raise(test, BOOKS_NOTIFY_STATEMENT_MISSING, subject, "Statement 2 2026-11");
    CHECK_EQ_U64(test, tick("2026-12-11", WORLD_NOON + 1), 1);
    check_raise(test, BOOKS_NOTIFY_FISCAL_MISSING, subject, "Fiscal 2 2026-11");
    CHECK_EQ_U64(test, tick("2026-12-11", WORLD_NOON + 2), 1);
    memset(subject, 0, sizeof subject);
    month_bytes(subject, "2026-11-01");
    check_raise(test, BOOKS_NOTIFY_UNMATCHED, subject, "Unmatched money 2026-11");
    CHECK_EQ_I64(test, raise.amount_cents, 3000 + 450);
    CHECK_EQ_U64(test, tick("2026-12-11", WORLD_NOON + 3), 1);
    check_raise(test, BOOKS_NOTIFY_MONTH_OPEN, subject, "Month 2026-11 not closed");
    CHECK_EQ_U64(test, tick("2026-12-11", WORLD_NOON + 4), 1);
    month_bytes(subject, "2026-10-01");
    subject[4] = 1;
    check_raise(test, BOOKS_NOTIFY_CLOSED_CHANGED, subject, "Closed month 2026-10 changed");
    CHECK_EQ_U64(test, strlen(raise.title), 28);
    CHECK_EQ_U64(test, tick("2026-12-11", WORLD_NOON + 5), 0);
    CHECK_EQ_U64(test, tick("2026-12-20", WORLD_NOON), 0);
    CHECK_EQ_U64(test, world_now()->opened, 5);
}

static void t_nothing_is_raised_before_its_day(ctest_t *test) {
    CHECK(test, troubled_world());
    CHECK_EQ_U64(test, tick("2026-12-01", WORLD_NOON), 1);
    CHECK_EQ_U64(test, raise.kind, BOOKS_NOTIFY_CLOSED_CHANGED);
    CHECK_EQ_U64(test, tick("2026-12-02", 86399), 0);
    CHECK_EQ_U64(test, tick("2026-12-03", 0), 1);
    CHECK_EQ_U64(test, raise.kind, BOOKS_NOTIFY_STATEMENT_MISSING);
    CHECK_EQ_U64(test, tick("2026-12-07", 86399), 0);
    CHECK_EQ_U64(test, tick("2026-12-08", 0), 1);
    CHECK_EQ_U64(test, raise.kind, BOOKS_NOTIFY_FISCAL_MISSING);
    CHECK_EQ_U64(test, tick("2026-12-08", 86399), 0);
    CHECK_EQ_U64(test, tick("2026-12-09", 0), 1);
    CHECK_EQ_U64(test, raise.kind, BOOKS_NOTIFY_UNMATCHED);
    CHECK_EQ_U64(test, tick("2026-12-10", 86399), 0);
    CHECK_EQ_U64(test, tick("2026-12-11", 0), 1);
    CHECK_EQ_U64(test, raise.kind, BOOKS_NOTIFY_MONTH_OPEN);
    CHECK_EQ_U64(test, tick("2026-12-11", 1), 0);
}

static void t_nothing_is_raised_for_a_clean_closed_month(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, world_close("2026-11-01", world_utc("2026-12-09", WORLD_NOON)));
    CHECK_EQ_U64(test, tick("2026-12-03", WORLD_NOON), 0);
    CHECK_EQ_U64(test, tick("2026-12-11", WORLD_NOON), 0);
    CHECK_EQ_U64(test, tick("2027-01-02", WORLD_NOON), 0);
    CHECK_EQ_U64(test, world_now()->opened, 0);
}

static bool waive(uint8_t item, uint8_t subject) {
    return world_mark(&(world_mark_spec){.month = "2026-11-01", .item = item, .action = BOOKS_MARK_WAIVE,
                                         .subject = subject, .decided_s = world_utc("2026-12-02", WORLD_NOON)});
}

static void t_waived_subjects_raise_nothing(ctest_t *test) {
    CHECK(test, troubled_world());
    CHECK(test, waive(BOOKS_ITEM_STATEMENTS, 2) && waive(BOOKS_ITEM_FISCAL, 2));
    CHECK(test, waive(BOOKS_ITEM_BANK_MATCHED, 0) && waive(BOOKS_ITEM_CASH, 0));
    CHECK_EQ_U64(test, tick("2026-12-10", WORLD_NOON), 1);
    CHECK_EQ_U64(test, raise.kind, BOOKS_NOTIFY_CLOSED_CHANGED);
    CHECK_EQ_U64(test, tick("2026-12-10", WORLD_NOON + 1), 0);
}

static void t_a_month_closed_again_is_a_new_subject(ctest_t *test) {
    CHECK(test, troubled_world());
    CHECK_EQ_U64(test, tick("2026-12-01", WORLD_NOON), 1);
    CHECK_EQ_U64(test, raise.subject[4], 1);
    CHECK(test, world_reopen("2026-10-01", world_utc("2026-12-01", WORLD_NOON + 60)));
    CHECK_EQ_U64(test, tick("2026-12-01", WORLD_NOON + 120), 0);
    CHECK(test, world_close("2026-10-01", world_utc("2026-12-01", WORLD_NOON + 180)));
    CHECK_EQ_U64(test, tick("2026-12-01", WORLD_NOON + 240), 0);
    CHECK(test, monthcheck_world_cash("2026-10-21", LEDGER_SHARED_IN, 300) == 5);
    CHECK_EQ_U64(test, tick("2026-12-01", WORLD_NOON + 300), 1);
    CHECK_EQ_U64(test, raise.kind, BOOKS_NOTIFY_CLOSED_CHANGED);
    CHECK_EQ_U64(test, raise.subject[4], 2);
}

static void t_months_before_the_books_are_ignored(ctest_t *test) {
    world_reset();
    CHECK(test, world_account("2027-01-01", NULL) == 1);
    CHECK_EQ_U64(test, tick("2026-12-20", WORLD_NOON), 0);
    CHECK_EQ_U64(test, world_tick(0, &raise), 0);
}

CTEST_SUITE("monthcheck_watch",
            {"each_kind_is_raised_once_in_order_one_per_tick", t_each_kind_is_raised_once_in_order_one_per_tick},
            {"nothing_is_raised_before_its_day", t_nothing_is_raised_before_its_day},
            {"nothing_is_raised_for_a_clean_closed_month", t_nothing_is_raised_for_a_clean_closed_month},
            {"waived_subjects_raise_nothing", t_waived_subjects_raise_nothing},
            {"a_month_closed_again_is_a_new_subject", t_a_month_closed_again_is_a_new_subject},
            {"months_before_the_books_are_ignored", t_months_before_the_books_are_ignored})
