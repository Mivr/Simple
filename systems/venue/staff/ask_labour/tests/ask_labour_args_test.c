#include <stdbool.h>
#include <stddef.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/ask_labour/tests/ask_labour_bench.h"

typedef struct case_t {
    uint16_t tool;
    const char *arguments;
    const char *text;
} case_t;

static const char k_hours_by_kind[] =
    "daily_hours: give 1 to 7.75 for part_time, 8 for full_time, none for owner or civil.";

static bool world(void) {
    return bench_world("2026-12-01", 10);
}

static void run_cases(ctest_t *test, const case_t *cases, size_t count) {
    CHECK(test, world());
    for (size_t index = 0; index < count; index++) {
        CHECK(test, labour_bench_refused(cases[index].tool, cases[index].arguments, cases[index].text));
    }
}

static void t_the_shape_of_the_arguments_comes_first(ctest_t *test) {
    static const case_t cases[] = {
        {STAFF_TOOL_LIST_CONTRACTS, "{\"month\":\"2026-11\"}", "unknown argument: month."},
        {STAFF_TOOL_SET_CONTRACT, "{\"bogus\":1,\"contract\":0}", "unknown argument: bogus."},
        {STAFF_TOOL_SET_ROLE, "{\"action\":\"set_role\"}", "unknown argument: action."},
        {STAFF_TOOL_GET_LABOUR_REPORT, "{\"date\":\"2026-11-01\"}", "unknown argument: date."},
        {STAFF_TOOL_GET_STAFF_COVERAGE, "{\"month\":\"2026-11\"}", "unknown argument: month."},
        {STAFF_TOOL_EXPORT_SCHEDULE, "{\"part\":\"hours\",\"x\":1}", "unknown argument: x."},
    };
    run_cases(test, cases, sizeof cases / sizeof cases[0]);
    CHECK(test, labour_bench_broken(STAFF_TOOL_LIST_CONTRACTS, "[1]"));
    CHECK(test, labour_bench_broken(STAFF_TOOL_APPROVE_SCHEDULE, "\"2026-11\""));
}

static void t_set_contract_checks_each_argument_in_schema_order(ctest_t *test) {
    static const case_t cases[] = {
        {STAFF_TOOL_SET_CONTRACT, "{\"contract\":0,\"person\":0}", "contract: give a whole number from 1 to 64."},
        {STAFF_TOOL_SET_CONTRACT, "{\"contract\":65}", "contract: give a whole number from 1 to 64."},
        {STAFF_TOOL_SET_CONTRACT, "{\"contract\":5}", "contract: no contract 5."},
        {STAFF_TOOL_SET_CONTRACT, "{\"person\":0}", "person: give a person id or email from people."},
        {STAFF_TOOL_SET_CONTRACT, "{\"person\":99}", "person: give a person id or email from people."},
        {STAFF_TOOL_SET_CONTRACT, "{\"person\":\"nobody@example.test\"}", "person: give a person id or email from people."},
        {STAFF_TOOL_SET_CONTRACT, "{\"person\":\"Ana Petrova\"}", "person: give a person id or email from people."},
        {STAFF_TOOL_SET_CONTRACT, "{\"person\":2,\"kind\":\"boss\"}", "kind: give part_time, full_time, owner or civil."},
        {STAFF_TOOL_SET_CONTRACT, "{\"daily_hours\":4.1}", "daily_hours: give hours from 1 to 8 in quarter hours."},
        {STAFF_TOOL_SET_CONTRACT, "{\"daily_hours\":8.25}", "daily_hours: give hours from 1 to 8 in quarter hours."},
        {STAFF_TOOL_SET_CONTRACT, "{\"daily_hours\":0.75}", "daily_hours: give hours from 1 to 8 in quarter hours."},
        {STAFF_TOOL_SET_CONTRACT, "{\"daily_hours\":\"4\"}", "daily_hours: give hours from 1 to 8 in quarter hours."},
        {STAFF_TOOL_SET_CONTRACT, "{\"reference_months\":5}", "reference_months: give 0 to 4."},
        {STAFF_TOOL_SET_CONTRACT, "{\"period_start\":\"2026-1\"}", "period_start: give a month as YYYY-MM."},
        {STAFF_TOOL_SET_CONTRACT, "{\"break_minutes\":61}", "break_minutes: give a whole number from 0 to 60."},
        {STAFF_TOOL_SET_CONTRACT, "{\"night_worker\":1}", "night_worker: give true or false."},
        {STAFF_TOOL_SET_CONTRACT, "{\"position\":\"Kitchen\"}", "position: give a position name from shifts list_positions."},
    };
    run_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_set_contract_day_errors_name_the_argument(ctest_t *test) {
    static const case_t cases[] = {
        {STAFF_TOOL_SET_CONTRACT, "{\"start_date\":\"2026-02-30\"}",
         "start_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."},
        {STAFF_TOOL_SET_CONTRACT, "{\"start_date\":\"\"}",
         "start_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."},
        {STAFF_TOOL_SET_CONTRACT, "{\"end_date\":\"2100-01-01\"}",
         "end_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."},
        {STAFF_TOOL_SET_CONTRACT, "{\"register_date\":7}",
         "register_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."},
        {STAFF_TOOL_SET_CONTRACT, "{\"medical_date\":\"2026-1-01\"}",
         "medical_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."},
    };
    run_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_set_contract_requires_and_combines_after_merging(ctest_t *test) {
    static const case_t cases[] = {
        {STAFF_TOOL_SET_CONTRACT, "{}", "person: required."},
        {STAFF_TOOL_SET_CONTRACT, "{\"person\":2}", "kind: required."},
        {STAFF_TOOL_SET_CONTRACT, "{\"person\":2,\"kind\":\"owner\"}", "start_date: required."},
        {STAFF_TOOL_SET_CONTRACT, "{\"person\":2,\"kind\":\"part_time\",\"start_date\":\"2026-10-01\"}",
         "daily_hours: required."},
        {STAFF_TOOL_SET_CONTRACT, "{\"person\":2,\"kind\":\"owner\",\"start_date\":\"2026-10-01\",\"daily_hours\":4}",
         k_hours_by_kind},
        {STAFF_TOOL_SET_CONTRACT,
         "{\"person\":2,\"kind\":\"full_time\",\"start_date\":\"2026-10-01\",\"daily_hours\":4}", k_hours_by_kind},
        {STAFF_TOOL_SET_CONTRACT,
         "{\"person\":2,\"kind\":\"part_time\",\"start_date\":\"2026-10-01\",\"daily_hours\":8}", k_hours_by_kind},
        {STAFF_TOOL_SET_CONTRACT,
         "{\"person\":2,\"kind\":\"civil\",\"start_date\":\"2026-10-01\",\"reference_months\":1}",
         "reference_months: give 0 for owner or civil."},
        {STAFF_TOOL_SET_CONTRACT,
         "{\"person\":2,\"kind\":\"part_time\",\"start_date\":\"2026-10-01\",\"daily_hours\":4,\"reference_months\":1}",
         "period_start: required with reference_months above 0."},
        {STAFF_TOOL_SET_CONTRACT,
         "{\"person\":2,\"kind\":\"part_time\",\"start_date\":\"2026-10-01\",\"daily_hours\":4,\"period_start\":"
         "\"2026-11\"}",
         "period_start: only with reference_months above 0."},
    };
    run_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_set_role_arguments(ctest_t *test) {
    static const case_t cases[] = {
        {STAFF_TOOL_SET_ROLE, "{}", "position: required."},
        {STAFF_TOOL_SET_ROLE, "{\"position\":\"Bar\"}", "role: required."},
        {STAFF_TOOL_SET_ROLE, "{\"position\":\"Kitchen\",\"role\":\"cook\"}",
         "position: give a position name from shifts list_positions."},
        {STAFF_TOOL_SET_ROLE, "{\"position\":\"\",\"role\":\"bar\"}",
         "position: give a position name from shifts list_positions."},
        {STAFF_TOOL_SET_ROLE, "{\"position\":\"BAR\",\"role\":\"cook\"}", "role: give bar, door or none."},
        {STAFF_TOOL_SET_ROLE, "{\"position\":\"Bar\",\"role\":2}", "role: give bar, door or none."},
    };
    run_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_report_arguments(ctest_t *test) {
    static const case_t cases[] = {
        {STAFF_TOOL_GET_LABOUR_REPORT, "{\"month\":\"2026-13\"}", "month: give a month as YYYY-MM."},
        {STAFF_TOOL_GET_LABOUR_REPORT, "{\"month\":\"1999-12\"}", "month: give a month as YYYY-MM."},
        {STAFF_TOOL_GET_LABOUR_REPORT, "{\"to_month\":\"2026\"}", "to_month: give a month as YYYY-MM."},
        {STAFF_TOOL_GET_LABOUR_REPORT, "{\"person\":\"x@example.test\"}", "person: give a person id or email from people."},
        {STAFF_TOOL_GET_LABOUR_REPORT, "{\"offset\":8193}", "offset: give a whole number from 0 to 8192."},
        {STAFF_TOOL_GET_LABOUR_REPORT, "{\"offset\":-1}", "offset: give a whole number from 0 to 8192."},
        {STAFF_TOOL_GET_LABOUR_REPORT, "{\"month\":\"2026-11\",\"to_month\":\"2026-10\"}",
         "to_month: must not be before month."},
        {STAFF_TOOL_GET_LABOUR_REPORT, "{\"month\":\"2026-11\",\"to_month\":\"2027-03\"}",
         "to_month: give at most four months from month."},
        {STAFF_TOOL_GET_LABOUR_REPORT, "{\"month\":\"2026-11\",\"to_month\":\"2026-10\",\"offset\":9000}",
         "offset: give a whole number from 0 to 8192."},
    };
    run_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_coverage_arguments(ctest_t *test) {
    static const case_t cases[] = {
        {STAFF_TOOL_GET_STAFF_COVERAGE, "{\"date\":\"2026-11-31\"}",
         "date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."},
        {STAFF_TOOL_GET_STAFF_COVERAGE, "{\"date\":\"2026-11-07\",\"from_date\":\"2026-11-01\"}",
         "date: give either date or from_date and to_date."},
        {STAFF_TOOL_GET_STAFF_COVERAGE, "{\"from_date\":\"2026-11-01\"}", "to_date: required with from_date."},
        {STAFF_TOOL_GET_STAFF_COVERAGE, "{\"to_date\":\"2026-11-01\"}", "from_date: required with to_date."},
        {STAFF_TOOL_GET_STAFF_COVERAGE, "{\"from_date\":\"2026-11-02\",\"to_date\":\"2026-11-01\"}",
         "to_date: must not be before from_date."},
        {STAFF_TOOL_GET_STAFF_COVERAGE, "{\"from_date\":\"2026-11-01\",\"to_date\":\"2026-12-02\"}",
         "to_date: give at most 31 nights from from_date."},
        {STAFF_TOOL_GET_STAFF_COVERAGE, "{\"offset\":1.5}", "offset: give a whole number from 0 to 8192."},
    };
    run_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_approve_and_export_arguments(ctest_t *test) {
    static const case_t cases[] = {
        {STAFF_TOOL_APPROVE_SCHEDULE, "{}", "month: required."},
        {STAFF_TOOL_APPROVE_SCHEDULE, "{\"month\":\"12-2026\"}", "month: give a month as YYYY-MM."},
        {STAFF_TOOL_EXPORT_SCHEDULE, "{}", "month: required."},
        {STAFF_TOOL_EXPORT_SCHEDULE, "{\"part\":\"hours\"}", "month: required."},
        {STAFF_TOOL_EXPORT_SCHEDULE, "{\"month\":\"2026-11\"}", "part: required."},
        {STAFF_TOOL_EXPORT_SCHEDULE, "{\"month\":\"2026-11\",\"part\":\"pay\"}", "part: give schedule or hours."},
        {STAFF_TOOL_EXPORT_SCHEDULE, "{\"month\":\"2026-11\",\"part\":\"hours\",\"offset\":\"1\"}",
         "offset: give a whole number from 0 to 8192."},
    };
    run_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_a_range_of_thirty_one_nights_and_four_months_is_accepted(ctest_t *test) {
    staff_answered_report nights = {.from_day = ask_labour_bench_day("2026-11-01"), .to_day = ask_labour_bench_day("2026-12-01")};
    staff_answered_report months = {.from_day = ask_labour_bench_day("2026-11-01"), .to_day = ask_labour_bench_day("2027-02-28")};
    CHECK(test, world());
    CHECK(test, bench_report(STAFF_TOOL_GET_STAFF_COVERAGE, "{\"from_date\":\"2026-11-01\",\"to_date\":\"2026-12-01\"}",
                             &nights));
    CHECK(test, bench_report(STAFF_TOOL_GET_LABOUR_REPORT, "{\"month\":\"2026-11\",\"to_month\":\"2027-02\"}", &months));
}

CTEST_SUITE("ask_labour_args", {"the_shape_of_the_arguments_comes_first", t_the_shape_of_the_arguments_comes_first},
            {"set_contract_checks_each_argument_in_schema_order", t_set_contract_checks_each_argument_in_schema_order},
            {"set_contract_day_errors_name_the_argument", t_set_contract_day_errors_name_the_argument},
            {"set_contract_requires_and_combines_after_merging", t_set_contract_requires_and_combines_after_merging},
            {"set_role_arguments", t_set_role_arguments}, {"report_arguments", t_report_arguments},
            {"coverage_arguments", t_coverage_arguments},
            {"approve_and_export_arguments", t_approve_and_export_arguments},
            {"a_range_of_thirty_one_nights_and_four_months_is_accepted",
             t_a_range_of_thirty_one_nights_and_four_months_is_accepted})
