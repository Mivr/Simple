#include <stdbool.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/ask_labour/tests/ask_labour_bench.h"

static staff_answered_report span(const char *first, const char *last) {
    staff_answered_report report = {.from_day = first == NULL ? 0 : ask_labour_bench_day(first),
                                    .to_day = last == NULL ? 0 : ask_labour_bench_day(last)};
    return report;
}

static void t_a_report_defaults_to_the_month_of_the_step(ctest_t *test) {
    staff_answered_report wanted = span("2026-12-01", "2026-12-31");
    CHECK(test, bench_world("2026-12-01", 10));
    CHECK(test, bench_report(STAFF_TOOL_GET_LABOUR_REPORT, "{}", &wanted));
    ask_labour_bench_set_now("2026-11-30", 23);
    wanted = span("2026-11-01", "2026-11-30");
    CHECK(test, bench_report(STAFF_TOOL_GET_LABOUR_REPORT, "{}", &wanted));
}

static void t_a_report_carries_months_person_and_offset(ctest_t *test) {
    staff_answered_report wanted = span("2026-11-01", "2027-02-28");
    CHECK(test, bench_world("2026-12-01", 10));
    wanted.person = BENCH_BAR_A;
    wanted.offset = 5;
    CHECK(test, bench_report(STAFF_TOOL_GET_LABOUR_REPORT,
                             "{\"month\":\"2026-11\",\"to_month\":\"2027-02\",\"person\":2,\"offset\":5}", &wanted));
    wanted = span("2026-02-01", "2026-02-28");
    wanted.person = BENCH_CAI;
    CHECK(test, bench_report(STAFF_TOOL_GET_LABOUR_REPORT, "{\"month\":\"2026-02\",\"person\":\"cai@example.test\"}",
                             &wanted));
}

static void t_a_report_range_is_checked(ctest_t *test) {
    CHECK(test, bench_world("2026-12-01", 10));
    CHECK(test, labour_bench_refused(STAFF_TOOL_GET_LABOUR_REPORT, "{\"month\":\"2026-11\",\"to_month\":\"2026-10\"}",
                              "to_month: must not be before month."));
    CHECK(test, labour_bench_refused(STAFF_TOOL_GET_LABOUR_REPORT, "{\"month\":\"2026-11\",\"to_month\":\"2027-03\"}",
                              "to_month: give at most four months from month."));
    CHECK(test, labour_bench_refused(STAFF_TOOL_GET_LABOUR_REPORT, "{\"to_month\":\"2026-11\"}",
                              "to_month: must not be before month."));
}

static void t_coverage_carries_one_night_a_range_or_the_default(ctest_t *test) {
    staff_answered_report wanted = span("2026-11-06", NULL);
    CHECK(test, bench_world("2026-12-01", 10));
    CHECK(test, bench_report(STAFF_TOOL_GET_STAFF_COVERAGE, "{\"date\":\"2026-11-06\"}", &wanted));
    wanted = span("2026-11-01", "2026-11-30");
    wanted.offset = 3;
    CHECK(test, bench_report(STAFF_TOOL_GET_STAFF_COVERAGE,
                             "{\"from_date\":\"2026-11-01\",\"to_date\":\"2026-11-30\",\"offset\":3}", &wanted));
    wanted = span(NULL, NULL);
    CHECK(test, bench_report(STAFF_TOOL_GET_STAFF_COVERAGE, "{}", &wanted));
    wanted = span("2026-11-01", "2026-12-01");
    CHECK(test, bench_report(STAFF_TOOL_GET_STAFF_COVERAGE, "{\"from_date\":\"2026-11-01\",\"to_date\":\"2026-12-01\"}",
                             &wanted));
}

static void t_coverage_forms_are_checked(ctest_t *test) {
    CHECK(test, bench_world("2026-12-01", 10));
    CHECK(test, labour_bench_refused(STAFF_TOOL_GET_STAFF_COVERAGE, "{\"date\":\"2026-11-06\",\"to_date\":\"2026-11-07\"}",
                              "date: give either date or from_date and to_date."));
    CHECK(test, labour_bench_refused(STAFF_TOOL_GET_STAFF_COVERAGE, "{\"from_date\":\"2026-11-06\"}",
                              "to_date: required with from_date."));
    CHECK(test, labour_bench_refused(STAFF_TOOL_GET_STAFF_COVERAGE, "{\"to_date\":\"2026-11-06\"}",
                              "from_date: required with to_date."));
    CHECK(test, labour_bench_refused(STAFF_TOOL_GET_STAFF_COVERAGE, "{\"from_date\":\"2026-11-06\",\"to_date\":\"2026-11-05\"}",
                              "to_date: must not be before from_date."));
    CHECK(test, labour_bench_refused(STAFF_TOOL_GET_STAFF_COVERAGE, "{\"from_date\":\"2026-11-01\",\"to_date\":\"2026-12-02\"}",
                              "to_date: give at most 31 nights from from_date."));
}

static void t_an_export_carries_month_part_and_offset(ctest_t *test) {
    staff_answered_records wanted = {.outcome = STAFF_OUTCOME_READ, .month_day = ask_labour_bench_month("2026-11"),
                                     .part = STAFF_PART_HOURS, .offset = 2};
    CHECK(test, bench_world("2026-12-01", 10));
    CHECK(test, ask_labour_bench_records(STAFF_TOOL_EXPORT_SCHEDULE, "{\"month\":\"2026-11\",\"part\":\"hours\",\"offset\":2}",
                              &wanted));
    wanted.part = STAFF_PART_SCHEDULE;
    wanted.offset = 0;
    CHECK(test, ask_labour_bench_records(STAFF_TOOL_EXPORT_SCHEDULE, "{\"month\":\"2026-11\",\"part\":\"schedule\"}", &wanted));
    CHECK(test, labour_bench_refused(STAFF_TOOL_EXPORT_SCHEDULE, "{\"month\":\"2026-11\"}", "part: required."));
    CHECK(test, labour_bench_refused(STAFF_TOOL_EXPORT_SCHEDULE, "{\"part\":\"hours\"}", "month: required."));
}

static void t_listing_contracts_takes_no_arguments(ctest_t *test) {
    staff_answered_records wanted = {.outcome = STAFF_OUTCOME_READ};
    CHECK(test, bench_world("2026-12-01", 10));
    CHECK(test, ask_labour_bench_records(STAFF_TOOL_LIST_CONTRACTS, "{}", &wanted));
    CHECK(test, labour_bench_refused(STAFF_TOOL_LIST_CONTRACTS, "{\"person\":2}", "unknown argument: person."));
}

CTEST_SUITE("ask_labour_read",
            {"a_report_defaults_to_the_month_of_the_step", t_a_report_defaults_to_the_month_of_the_step},
            {"a_report_carries_months_person_and_offset", t_a_report_carries_months_person_and_offset},
            {"a_report_range_is_checked", t_a_report_range_is_checked},
            {"coverage_carries_one_night_a_range_or_the_default", t_coverage_carries_one_night_a_range_or_the_default},
            {"coverage_forms_are_checked", t_coverage_forms_are_checked},
            {"an_export_carries_month_part_and_offset", t_an_export_carries_month_part_and_offset},
            {"listing_contracts_takes_no_arguments", t_listing_contracts_takes_no_arguments})
