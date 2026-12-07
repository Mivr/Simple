#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/labourwatch/tests/labourwatch_bench.h"

static notify_raise last_raise;

static bool tick_on(const char *day) {
    return labourwatch_bench_tick(bench_noon(day)) == EVTEST_OK;
}

static bool raised_now(void) {
    core_str_t title;
    return labourwatch_bench_raised(&last_raise, &title);
}

static bool quiet_after_opening(const char *day) {
    return bench_open_what_was_raised() == EVTEST_OK && tick_on(day) && labourwatch_bench_total() == 0;
}

static void t_a_blocking_finding_of_the_last_14_nights_raises_once(ctest_t *test) {
    CHECK(test, labourwatch_bench_scene() && bench_short_rest());
    CHECK(test, tick_on("2026-11-24"));
    CHECK_EQ_U64(test, labourwatch_bench_total(), 1);
    CHECK(test, raised_now());
    CHECK_EQ_U64(test, last_raise.kind, NOTIFY_KIND_LABOUR_FINDING);
    CHECK(test, bench_titled("Labour rule 2 2026-11-21"));
    CHECK_EQ_U64(test, bench_word(last_raise.subject, 0), BENCH_BEN);
    CHECK_EQ_U64(test, bench_word(last_raise.subject, LABOURWATCH_WEEK_AT),
                 (uint32_t)eutime_week_monday(labourwatch_bench_day("2026-11-21")));
    CHECK_EQ_U64(test, last_raise.subject[LABOURWATCH_RULE_AT], CONTRACTS_RULE_REST_SHORT);
    CHECK_EQ_I64(test, last_raise.night, labourwatch_bench_day("2026-11-21"));
    CHECK(test, quiet_after_opening("2026-11-24"));
}

static void t_a_finding_older_than_14_nights_raises_nothing(ctest_t *test) {
    CHECK(test, labourwatch_bench_scene() && bench_short_rest());
    CHECK(test, tick_on("2026-12-06"));
    CHECK_EQ_U64(test, labourwatch_bench_total(), 0);
}

static void t_the_next_months_schedule_is_asked_for_from_the_25th(ctest_t *test) {
    CHECK(test, labourwatch_bench_scene());
    CHECK(test, tick_on("2026-11-24"));
    CHECK_EQ_U64(test, labourwatch_bench_total(), 0);
    CHECK(test, tick_on("2026-11-25"));
    CHECK_EQ_U64(test, labourwatch_bench_total(), 1);
    CHECK(test, raised_now());
    CHECK_EQ_U64(test, last_raise.kind, NOTIFY_KIND_SCHEDULE_UNAPPROVED);
    CHECK(test, bench_titled("Schedule 2026-12 not approved"));
    CHECK_EQ_U64(test, bench_word(last_raise.subject, 0), (uint32_t)labourwatch_bench_month("2026-12"));
    CHECK_EQ_I64(test, last_raise.night, labourwatch_bench_month("2026-12"));
    CHECK(test, quiet_after_opening("2026-11-26"));
}

static void t_an_approved_next_month_is_not_asked_for(ctest_t *test) {
    staff_schedule_row row = {.start_utc = labourwatch_bench_at("2026-12-04", 22, 0), .person = BENCH_BEN, .position = BENCH_BAR,
                              .slot = 1};
    row.end_utc = row.start_utc + (int64_t)BENCH_NIGHT_MINUTES * 60;
    CHECK(test, labourwatch_bench_scene());
    CHECK(test, bench_approve(labourwatch_bench_month("2026-12"), &row));
    CHECK(test, contracts_approval_of(labourwatch_bench_book(), labourwatch_bench_month("2026-12")) != NULL);
    CHECK(test, tick_on("2026-11-27"));
    CHECK_EQ_U64(test, labourwatch_bench_total(), 0);
}

static void t_a_final_night_that_fails_the_staffing_rule_raises_once(ctest_t *test) {
    CHECK(test, labourwatch_bench_scene() && bench_unstaffed_final_night());
    CHECK(test, tick_on("2026-11-24"));
    CHECK_EQ_U64(test, labourwatch_bench_total(), 1);
    CHECK(test, raised_now());
    CHECK_EQ_U64(test, last_raise.kind, NOTIFY_KIND_COVERAGE);
    CHECK(test, bench_titled("Staffing 2026-11-19"));
    CHECK_EQ_U64(test, bench_word(last_raise.subject, 0), (uint32_t)labourwatch_bench_day("2026-11-19"));
    CHECK_EQ_I64(test, last_raise.night, labourwatch_bench_day("2026-11-19"));
    CHECK(test, quiet_after_opening("2026-11-24"));
}

static void t_a_night_that_is_not_final_raises_no_staffing_notice(ctest_t *test) {
    bench_sales sales = {VENUE_MONEY_LANE_BAR, BENCH_H_2300, 30, 900};
    CHECK(test, labourwatch_bench_scene() && bench_role(BENCH_BAR, STAFF_ROLE_BAR));
    CHECK(test, labourwatch_bench_receipts(labourwatch_bench_day("2026-11-19"), &sales));
    CHECK(test, tick_on("2026-11-24"));
    CHECK_EQ_U64(test, labourwatch_bench_total(), 0);
}

static void t_a_staffed_night_raises_nothing(ctest_t *test) {
    staff_contract owner = labourwatch_bench_contract(BENCH_ANA, STAFF_KIND_OWNER, "2025-03-01", 0);
    bench_shift_spec shift = {3, "2026-11-19", 22, 0, BENCH_NIGHT_MINUTES, BENCH_BAR, BENCH_ANA};
    bench_sales sales = {VENUE_MONEY_LANE_BAR, BENCH_H_2300, 30, 900};
    CHECK(test, labourwatch_bench_scene() && labourwatch_bench_put(&owner) && bench_role(BENCH_BAR, STAFF_ROLE_BAR));
    CHECK(test, labourwatch_bench_shift(&shift));
    CHECK(test, labourwatch_bench_receipts(labourwatch_bench_day("2026-11-19"), &sales) && bench_final(labourwatch_bench_day("2026-11-19")));
    CHECK(test, tick_on("2026-11-24"));
    CHECK_EQ_U64(test, labourwatch_bench_total(), 0);
}

static bool next_kind_is(uint16_t kind) {
    return tick_on("2026-11-25") && labourwatch_bench_total() == 1 && raised_now() && last_raise.kind == kind &&
           bench_open_what_was_raised() == EVTEST_OK;
}

static void t_each_tick_raises_at_most_one_notice_in_order(ctest_t *test) {
    CHECK(test, labourwatch_bench_scene() && bench_short_rest() && bench_unstaffed_final_night());
    CHECK(test, next_kind_is(NOTIFY_KIND_LABOUR_FINDING));
    CHECK(test, next_kind_is(NOTIFY_KIND_SCHEDULE_UNAPPROVED));
    CHECK(test, next_kind_is(NOTIFY_KIND_COVERAGE));
    CHECK(test, tick_on("2026-11-25"));
    CHECK_EQ_U64(test, labourwatch_bench_total(), 0);
}

CTEST_SUITE("labourwatch_watch",
            {"a_blocking_finding_of_the_last_14_nights_raises_once",
             t_a_blocking_finding_of_the_last_14_nights_raises_once},
            {"a_finding_older_than_14_nights_raises_nothing", t_a_finding_older_than_14_nights_raises_nothing},
            {"the_next_months_schedule_is_asked_for_from_the_25th",
             t_the_next_months_schedule_is_asked_for_from_the_25th},
            {"an_approved_next_month_is_not_asked_for", t_an_approved_next_month_is_not_asked_for},
            {"a_final_night_that_fails_the_staffing_rule_raises_once",
             t_a_final_night_that_fails_the_staffing_rule_raises_once},
            {"a_night_that_is_not_final_raises_no_staffing_notice",
             t_a_night_that_is_not_final_raises_no_staffing_notice},
            {"a_staffed_night_raises_nothing", t_a_staffed_night_raises_nothing},
            {"each_tick_raises_at_most_one_notice_in_order", t_each_tick_raises_at_most_one_notice_in_order})
