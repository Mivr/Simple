#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/monthcheck/tests/monthcheck_world.h"

static monthcheck_list list;
static world_raise raise;

static const int64_t payments[BOOKS_AMOUNTS] = {10000, 20000, 0, 30000, 0};
static const int64_t vat[BOOKS_AMOUNTS] = {0, 30000, 0, 0, 5000};

static const monthcheck_item *item(uint8_t kind) {
    return &list.items[kind - 1u];
}

static bool check_november(void) {
    return world_check("2026-11-01", "2026-12-09", &list);
}

static void expect_not_set_up(ctest_t *test, uint8_t kind, uint8_t code) {
    CHECK_EQ_U64(test, item(kind)->state, MONTHCHECK_OPEN);
    CHECK_EQ_U64(test, item(kind)->code, code);
    CHECK_EQ_I64(test, item(kind)->day, world_day("2026-11-01"));
    CHECK_EQ_U64(test, item(kind)->subject, 0);
}

static bool covered_account(const char *opened, const char *closed, const char *last_day) {
    return world_account(opened, closed) == 1 &&
           world_statement(&(world_statement_spec){.account = 1, .from = opened, .until = last_day, .file = 5}) == 1;
}

static bool report(uint8_t kind, const int64_t *amounts, uint32_t file) {
    return world_report(&(world_report_spec){.device = 1, .kind = kind, .source = BOOKS_REPORT_PRINTED,
                                             .month = "2026-11-01", .amounts = amounts, .file = file});
}

static bool reported_device(void) {
    return world_device(BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS, "2026-01-01") == 1 &&
           world_receipt("2026-11-14", BOOKS_REGISTER_BAR, 10000, 20000) &&
           report(BOOKS_REPORT_PAYMENTS, payments, 11) && report(BOOKS_REPORT_VAT, vat, 12);
}

static bool shift(uint32_t person, uint8_t flags, int32_t pay) {
    return world_shift(&(world_shift_spec){.night = "2026-11-14", .slot = 1, .person = person, .flags = flags,
                                           .pay = pay});
}

static bool waive(uint8_t kind) {
    return world_mark(&(world_mark_spec){.month = "2026-11-01", .item = kind, .action = BOOKS_MARK_WAIVE,
                                         .decided_s = world_utc("2026-12-04", WORLD_NOON)});
}

static void t_a_month_with_nothing_registered_is_not_done(ctest_t *test) {
    world_reset();
    CHECK(test, check_november());
    expect_not_set_up(test, BOOKS_ITEM_STATEMENTS, MONTHCHECK_CODE_NO_ACCOUNT);
    expect_not_set_up(test, BOOKS_ITEM_FISCAL, MONTHCHECK_CODE_NO_DEVICE);
    expect_not_set_up(test, BOOKS_ITEM_BANK_MATCHED, MONTHCHECK_CODE_NO_ACCOUNT);
    expect_not_set_up(test, BOOKS_ITEM_SHIFTS, MONTHCHECK_CODE_NO_SHIFT);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_INVOICES)->state, MONTHCHECK_DONE);
    CHECK_EQ_U64(test, list.ready, 0);
    CHECK(test, world_check("2026-11-01", "2026-12-02", &list));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_STATEMENTS)->state, MONTHCHECK_NOT_YET);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_STATEMENTS)->code, MONTHCHECK_CODE_NO_ACCOUNT);
}

static void t_an_account_in_the_month_makes_statements_and_matching_done(ctest_t *test) {
    world_reset();
    CHECK(test, covered_account("2026-10-01", NULL, "2026-11-30"));
    CHECK(test, check_november());
    CHECK_EQ_U64(test, item(BOOKS_ITEM_STATEMENTS)->state, MONTHCHECK_DONE);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_BANK_MATCHED)->state, MONTHCHECK_DONE);
    expect_not_set_up(test, BOOKS_ITEM_FISCAL, MONTHCHECK_CODE_NO_DEVICE);
}

static void t_an_account_closed_before_the_month_counts_as_none(ctest_t *test) {
    world_reset();
    CHECK(test, covered_account("2026-10-01", "2026-10-20", "2026-10-20"));
    CHECK(test, world_check("2026-10-01", "2026-12-08", &list));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_STATEMENTS)->state, MONTHCHECK_DONE);
    CHECK(test, check_november());
    expect_not_set_up(test, BOOKS_ITEM_STATEMENTS, MONTHCHECK_CODE_NO_ACCOUNT);
    expect_not_set_up(test, BOOKS_ITEM_BANK_MATCHED, MONTHCHECK_CODE_NO_ACCOUNT);
}

static void t_a_device_active_in_the_month_makes_fiscal_checkable(ctest_t *test) {
    world_reset();
    CHECK_EQ_U64(test, world_device(BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS, "2026-12-01"), 1);
    CHECK(test, check_november());
    expect_not_set_up(test, BOOKS_ITEM_FISCAL, MONTHCHECK_CODE_NO_DEVICE);
    world_reset();
    CHECK_EQ_U64(test, world_device(BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS, "2026-01-01"), 1);
    CHECK(test, check_november());
    CHECK_EQ_U64(test, item(BOOKS_ITEM_FISCAL)->code, MONTHCHECK_CODE_REPORT_MISSING);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_FISCAL)->subject, 1);
    world_reset();
    CHECK(test, reported_device());
    CHECK(test, check_november());
    CHECK_EQ_U64(test, item(BOOKS_ITEM_FISCAL)->state, MONTHCHECK_DONE);
}

static void t_a_shift_with_a_person_makes_shifts_done(ctest_t *test) {
    world_reset();
    CHECK(test, shift(0, STAFF_ROW_TIMES_FIXED, 0));
    CHECK(test, check_november());
    expect_not_set_up(test, BOOKS_ITEM_SHIFTS, MONTHCHECK_CODE_NO_SHIFT);
    world_reset();
    CHECK(test, shift(WORLD_PERSON, STAFF_ROW_TIMES_FIXED | STAFF_ROW_PAY_FIXED, 8000));
    CHECK(test, check_november());
    CHECK_EQ_U64(test, item(BOOKS_ITEM_SHIFTS)->state, MONTHCHECK_DONE);
}

static void t_a_waiver_settles_a_step_with_nothing_registered(ctest_t *test) {
    world_reset();
    CHECK(test, waive(BOOKS_ITEM_FISCAL) && waive(BOOKS_ITEM_SHIFTS));
    CHECK(test, check_november());
    CHECK_EQ_U64(test, item(BOOKS_ITEM_FISCAL)->state, MONTHCHECK_WAIVED);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_FISCAL)->code, MONTHCHECK_CODE_NONE);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_SHIFTS)->state, MONTHCHECK_WAIVED);
    expect_not_set_up(test, BOOKS_ITEM_STATEMENTS, MONTHCHECK_CODE_NO_ACCOUNT);
}

static uint32_t tick(const char *day) {
    return world_tick(world_utc(day, WORLD_NOON), &raise);
}

static void t_the_watch_raises_no_unmatched_money_without_an_account(ctest_t *test) {
    world_reset();
    CHECK(test, world_count("2026-11-30"));
    CHECK_EQ_U64(test, tick("2026-12-10"), 0);
    CHECK_EQ_U64(test, tick("2026-12-11"), 1);
    CHECK_EQ_U64(test, raise.kind, BOOKS_NOTIFY_MONTH_OPEN);
    CHECK(test, monthcheck_world_cash("2026-11-20", LEDGER_SHARED_OUT, 300) == 1);
    CHECK_EQ_U64(test, tick("2026-12-12"), 1);
    CHECK_EQ_U64(test, raise.kind, BOOKS_NOTIFY_UNMATCHED);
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
