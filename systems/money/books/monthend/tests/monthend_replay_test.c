#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/monthend/tests/monthend_world.h"

static monthend_months live;
static uint32_t logged;

static void count(uint8_t outcome) {
    if (outcome == BENCH_ACCEPTED || (outcome >= 1u && outcome <= BOOKS_MONTHEND_REJECT_MAX)) logged++;
}

static void waive_account(int32_t month, const char *note) {
    world_mark made = world_waiver(month, BOOKS_ITEM_STATEMENTS, 4, note);
    count(world_mark_outcome(&made));
}

static void waive_device(int32_t month, const char *note) {
    world_mark made = world_waiver(month, BOOKS_ITEM_FISCAL, 2, note);
    made.request.report = BOOKS_REPORT_PAYMENTS;
    count(world_mark_outcome(&made));
}

static void confirm(int32_t month, uint8_t item, const char *note) {
    world_mark made = world_confirm(month, item, BOOKS_MARK_CONFIRM, note);
    count(world_mark_outcome(&made));
}

static void withdraw(int32_t month, uint8_t item, uint8_t subject, uint8_t report) {
    world_mark made = world_confirm(month, item, BOOKS_MARK_WITHDRAW, NULL);
    made.request.subject = subject;
    made.request.report = report;
    count(world_mark_outcome(&made));
}

static void close_month(int32_t month, int64_t later_s) {
    world_close made = world_closing(month);
    made.seconds += later_s;
    count(world_close_outcome(&made));
}

static void reopen(int32_t month, const char *note) {
    world_reopen made = world_reopening(month, note);
    count(world_reopen_outcome(&made));
}

static void put_class(const char *eik, uint8_t class_kind) {
    world_class made = world_class_of(eik, class_kind);
    count(world_class_outcome(&made));
}

static void marks_of(int32_t month) {
    waive_account(month, "Account closed on the 12th");
    waive_device(month, "Device prints VAT groups only");
    waive_device(month, "Device prints VAT groups only");
    withdraw(month, BOOKS_ITEM_FISCAL, 2, BOOKS_REPORT_PAYMENTS);
    withdraw(month, BOOKS_ITEM_FISCAL, 2, BOOKS_REPORT_PAYMENTS);
    confirm(month, BOOKS_ITEM_PAPER_INVOICES_SCANNED, NULL);
    confirm(month, BOOKS_ITEM_UNDOCUMENTED_REVIEWED, "Reviewed with the manager");
    confirm(month, BOOKS_ITEM_PACKAGE_SENT, NULL);
}

static bool scenario(void) {
    int32_t september = world_month("2026-09"), october = world_month("2026-10");
    if (!monthend_bench_open()) return false;
    logged = 0;
    marks_of(october);
    marks_of(september);
    close_month(september, 0);
    close_month(september, 0);
    confirm(september, BOOKS_ITEM_PACKAGE_SENT, NULL);
    reopen(september, "Bank fee booked late");
    close_month(september, WORLD_DAY_S + 3600);
    close_month(october, 0);
    put_class(world_eik_long, BOOKS_CLASS_SECURITY);
    put_class(world_eik_short, BOOKS_CLASS_STOCK);
    put_class(world_eik_short, BOOKS_CLASS_STOCK);
    put_class(world_eik_long, BOOKS_CLASS_NONE);
    put_class("123", BOOKS_CLASS_FEES);
    memcpy(&live, bench_months(), sizeof live);
    return true;
}

static void t_the_scenario_logs_one_fact_per_accepted_or_refused_command(ctest_t *test) {
    CHECK(test, scenario());
    CHECK_EQ_U64(test, logged, 24);
    CHECK_EQ_U64(test, live.n_marks, 9);
    CHECK_EQ_U64(test, live.n_months, 2);
    CHECK_EQ_U64(test, live.n_classes, 2);
    CHECK_EQ_U64(test, live.n_rejected, 6);
    CHECK_EQ_U64(test, monthend_month_of(&live, world_month("2026-09"))->closes, 2);
    CHECK(test, monthend_month_closed(&live, world_month("2026-10")));
}

static void t_replaying_the_log_into_a_zero_slice_gives_the_same_bytes(ctest_t *test) {
    CHECK(test, scenario());
    CHECK_EQ_I64(test, evtest_kit_refold(monthend_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, bench_months(), sizeof live, &live, sizeof live);
}

static void t_replaying_twice_gives_the_same_bytes_again(ctest_t *test) {
    CHECK(test, scenario());
    CHECK_EQ_I64(test, evtest_kit_refold(monthend_bench_kit()), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_refold(monthend_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, bench_months(), sizeof live, &live, sizeof live);
}

CTEST_SUITE("monthend_replay",
    {"the_scenario_logs_one_fact_per_accepted_or_refused_command",
     t_the_scenario_logs_one_fact_per_accepted_or_refused_command},
    {"replaying_the_log_into_a_zero_slice_gives_the_same_bytes",
     t_replaying_the_log_into_a_zero_slice_gives_the_same_bytes},
    {"replaying_twice_gives_the_same_bytes_again", t_replaying_twice_gives_the_same_bytes_again})
