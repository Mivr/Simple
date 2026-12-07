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

static bool shift(const char *night, uint8_t slot, uint32_t person, uint8_t flags) {
    return world_shift(&(world_shift_spec){.night = night, .slot = slot, .person = person, .flags = flags,
                                           .pay = person == 0 ? 0 : 5000});
}

static bool confirm(uint8_t item_kind, uint8_t action, const char *day) {
    return world_mark(&(world_mark_spec){.month = "2026-11-01", .item = item_kind, .action = action,
                                         .decided_s = world_utc(day, WORLD_NOON)});
}

static bool closed_clean_month(void) {
    return world_clean_month() && world_close("2026-11-01", world_utc("2026-12-09", WORLD_NOON));
}

static void t_a_night_with_receipts_and_nobody_on_shift(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, world_receipt("2026-11-21", BOOKS_REGISTER_DOOR, 1500, 0));
    CHECK(test, shift("2026-11-21", 1, 0, STAFF_ROW_TIMES_FIXED));
    CHECK(test, check_on("2026-12-04"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_SHIFTS)->state, MONTHCHECK_NOT_YET);
    CHECK(test, check_on("2026-12-05"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_SHIFTS)->state, MONTHCHECK_OPEN);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_SHIFTS)->code, MONTHCHECK_CODE_NIGHT_UNSTAFFED);
    CHECK_EQ_I64(test, item(BOOKS_ITEM_SHIFTS)->day, world_day("2026-11-21"));
    CHECK(test, shift("2026-11-21", 2, WORLD_PERSON + 1u, STAFF_ROW_TIMES_FIXED));
    CHECK(test, check_on("2026-12-05"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_SHIFTS)->state, MONTHCHECK_DONE);
}

static void t_shifts_without_fixed_times(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, shift("2026-11-07", 1, WORLD_PERSON, 0));
    CHECK(test, shift("2026-11-28", 1, WORLD_PERSON, 0));
    CHECK(test, shift("2026-11-28", 2, WORLD_PERSON + 2u, STAFF_ROW_TIMES_FIXED));
    CHECK(test, check_on("2026-12-05"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_SHIFTS)->code, MONTHCHECK_CODE_TIMES_NOT_FIXED);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_SHIFTS)->count, 2);
    CHECK_EQ_I64(test, item(BOOKS_ITEM_SHIFTS)->day, world_day("2026-11-07"));
}

static void t_the_persons_items_need_a_live_confirmation(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, confirm(BOOKS_ITEM_PAPER_INVOICES_SCANNED, BOOKS_MARK_WITHDRAW, "2026-12-05"));
    CHECK(test, check_on("2026-12-04"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_PAPER_INVOICES_SCANNED)->state, MONTHCHECK_NOT_YET);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_PAPER_INVOICES_SCANNED)->code, MONTHCHECK_CODE_NOT_CONFIRMED);
    CHECK(test, check_on("2026-12-05"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_PAPER_INVOICES_SCANNED)->state, MONTHCHECK_OPEN);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_UNDOCUMENTED_REVIEWED)->state, MONTHCHECK_DONE);
    CHECK_EQ_U64(test, list.ready, 0);
}

static void t_the_package_is_confirmed_after_the_last_close(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, confirm(BOOKS_ITEM_PACKAGE_SENT, BOOKS_MARK_CONFIRM, "2026-12-08"));
    CHECK(test, check_on("2026-12-11"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_PACKAGE_SENT)->state, MONTHCHECK_OPEN);
    CHECK(test, world_close("2026-11-01", world_utc("2026-12-09", WORLD_NOON)));
    CHECK(test, check_on("2026-12-11"));
    CHECK_EQ_U64(test, list.closed, 1);
    CHECK_EQ_U64(test, list.ready, 0);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_PACKAGE_SENT)->state, MONTHCHECK_OPEN);
    CHECK(test, confirm(BOOKS_ITEM_PACKAGE_SENT, BOOKS_MARK_CONFIRM, "2026-12-10"));
    CHECK(test, check_on("2026-12-11"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_PACKAGE_SENT)->state, MONTHCHECK_DONE);
}

static void t_a_reopened_month_needs_the_package_again(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, world_close("2026-11-01", world_utc("2026-12-09", WORLD_NOON)));
    CHECK(test, confirm(BOOKS_ITEM_PACKAGE_SENT, BOOKS_MARK_CONFIRM, "2026-12-10"));
    CHECK(test, world_reopen("2026-11-01", world_utc("2026-12-12", WORLD_NOON)));
    CHECK(test, check_on("2026-12-12"));
    CHECK_EQ_U64(test, list.closed, 0);
    CHECK_EQ_U64(test, list.ready, 1);
    CHECK_EQ_U64(test, item(BOOKS_ITEM_PACKAGE_SENT)->state, MONTHCHECK_OPEN);
    CHECK(test, world_close("2026-11-01", world_utc("2026-12-13", WORLD_NOON)));
    CHECK(test, check_on("2026-12-13"));
    CHECK_EQ_U64(test, item(BOOKS_ITEM_PACKAGE_SENT)->state, MONTHCHECK_OPEN);
}

static void t_a_closed_month_changes_with_its_cash(ctest_t *test) {
    CHECK(test, closed_clean_month());
    CHECK(test, check_on("2026-12-10"));
    CHECK_EQ_U64(test, list.changed, 0);
    CHECK(test, monthcheck_world_cash("2026-11-22", LEDGER_SHARED_IN, 700) == 3);
    CHECK(test, check_on("2026-12-10"));
    CHECK_EQ_U64(test, list.changed, 1);
}

static void t_a_closed_month_changes_with_its_shifts_and_receipts(ctest_t *test) {
    CHECK(test, closed_clean_month());
    CHECK(test, world_shift(&(world_shift_spec){.night = "2026-11-14", .slot = 1, .person = WORLD_PERSON,
                                                .flags = STAFF_ROW_TIMES_FIXED | STAFF_ROW_PAY_FIXED,
                                                .pay = 9000}));
    CHECK(test, check_on("2026-12-10"));
    CHECK_EQ_U64(test, list.changed, 1);
    CHECK(test, closed_clean_month());
    CHECK(test, world_receipt("2026-11-30", BOOKS_REGISTER_BAR, 400, 0));
    CHECK(test, check_on("2026-12-10"));
    CHECK_EQ_U64(test, list.changed, 1);
}

static void t_an_open_month_is_never_changed(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, monthcheck_world_cash("2026-11-22", LEDGER_SHARED_IN, 700) == 3);
    CHECK(test, check_on("2026-12-10"));
    CHECK_EQ_U64(test, list.closed, 0);
    CHECK_EQ_U64(test, list.changed, 0);
}

CTEST_SUITE("monthcheck_people",
            {"a_night_with_receipts_and_nobody_on_shift", t_a_night_with_receipts_and_nobody_on_shift},
            {"shifts_without_fixed_times", t_shifts_without_fixed_times},
            {"the_persons_items_need_a_live_confirmation", t_the_persons_items_need_a_live_confirmation},
            {"the_package_is_confirmed_after_the_last_close", t_the_package_is_confirmed_after_the_last_close},
            {"a_reopened_month_needs_the_package_again", t_a_reopened_month_needs_the_package_again},
            {"a_closed_month_changes_with_its_cash", t_a_closed_month_changes_with_its_cash},
            {"a_closed_month_changes_with_its_shifts_and_receipts",
             t_a_closed_month_changes_with_its_shifts_and_receipts},
            {"an_open_month_is_never_changed", t_an_open_month_is_never_changed})
