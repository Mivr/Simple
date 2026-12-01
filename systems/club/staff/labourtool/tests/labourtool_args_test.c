#include "ctest/ctest.h"
#include "systems/club/staff/labourtool/tests/ltfx.h"

typedef struct {
    const char *tool;
    const char *arguments;
    const char *text;
} case_t;

static const char k_hours_by_kind[] =
    "daily_hours: give 1 to 7.75 for part_time, 8 for full_time, none for owner or civil.\n";

static bool world(void) {
    return ltfx_open(ltfx_local("2026-12-01", 10, 0)) && ltfx_person("Ana Petrova", "ana@example.test") == 1 &&
           ltfx_person("Bar A", "bar-a@example.test") == 2;
}

static void run_cases(ctest_t *test, const case_t *cases, size_t count) {
    size_t index;
    CHECK(test, world());
    for (index = 0; index < count; index++) {
        CHECK_EQ_STR(test, ltfx_error(cases[index].tool, cases[index].arguments), cases[index].text);
    }
    CHECK_EQ_U64(test, ltfx_submits(), 0);
}

static void t_the_shape_of_the_arguments_comes_first(ctest_t *test) {
    static const case_t cases[] = {
        {"list_contracts", "[1]", "arguments: give a JSON object.\n"},
        {"list_contracts", "{\"month\":\"2026-11\"}", "unknown argument: month.\n"},
        {"set_contract", "{\"bogus\":1,\"contract\":0}", "unknown argument: bogus.\n"},
        {"set_role", "{\"action\":\"set_role\"}", "unknown argument: action.\n"},
        {"get_labour_report", "{\"date\":\"2026-11-01\"}", "unknown argument: date.\n"},
        {"get_staff_coverage", "{\"month\":\"2026-11\"}", "unknown argument: month.\n"},
        {"approve_schedule", "\"2026-11\"", "arguments: give a JSON object.\n"},
        {"export_schedule", "{\"part\":\"hours\",\"x\":1}", "unknown argument: x.\n"},
    };
    run_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_set_contract_checks_each_argument_in_schema_order(ctest_t *test) {
    static const case_t cases[] = {
        {"set_contract", "{\"contract\":0,\"person\":0}", "contract: give a whole number from 1 to 64.\n"},
        {"set_contract", "{\"contract\":65}", "contract: give a whole number from 1 to 64.\n"},
        {"set_contract", "{\"contract\":5}", "contract: no contract 5.\n"},
        {"set_contract", "{\"person\":0}", "person: give a person id or email from people.\n"},
        {"set_contract", "{\"person\":99}", "person: give a person id or email from people.\n"},
        {"set_contract", "{\"person\":\"nobody@example.test\"}", "person: give a person id or email from people.\n"},
        {"set_contract", "{\"person\":\"Ana Petrova\"}", "person: give a person id or email from people.\n"},
        {"set_contract", "{\"person\":2,\"kind\":\"boss\"}", "kind: give part_time, full_time, owner or civil.\n"},
        {"set_contract", "{\"daily_hours\":4.1}", "daily_hours: give hours from 1 to 8 in quarter hours.\n"},
        {"set_contract", "{\"daily_hours\":8.25}", "daily_hours: give hours from 1 to 8 in quarter hours.\n"},
        {"set_contract", "{\"daily_hours\":0.75}", "daily_hours: give hours from 1 to 8 in quarter hours.\n"},
        {"set_contract", "{\"daily_hours\":\"4\"}", "daily_hours: give hours from 1 to 8 in quarter hours.\n"},
        {"set_contract", "{\"reference_months\":5}", "reference_months: give 0 to 4.\n"},
        {"set_contract", "{\"period_start\":\"2026-1\"}", "period_start: give a month as YYYY-MM.\n"},
        {"set_contract", "{\"break_minutes\":61}", "break_minutes: give a whole number from 0 to 60.\n"},
        {"set_contract", "{\"night_worker\":1}", "night_worker: give true or false.\n"},
        {"set_contract", "{\"position\":\"Kitchen\"}", "position: give a position name from shifts list_positions.\n"},
    };
    run_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_set_contract_day_errors_name_the_argument(ctest_t *test) {
    static const case_t cases[] = {
        {"set_contract", "{\"start_date\":\"2026-02-30\"}",
         "start_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.\n"},
        {"set_contract", "{\"start_date\":\"\"}",
         "start_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.\n"},
        {"set_contract", "{\"end_date\":\"2100-01-01\"}",
         "end_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.\n"},
        {"set_contract", "{\"register_date\":7}",
         "register_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.\n"},
        {"set_contract", "{\"medical_date\":\"2026-1-01\"}",
         "medical_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.\n"},
    };
    run_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_set_contract_requires_and_combines_after_merging(ctest_t *test) {
    static const case_t cases[] = {
        {"set_contract", "{}", "person: required.\n"},
        {"set_contract", "{\"person\":2}", "kind: required.\n"},
        {"set_contract", "{\"person\":2,\"kind\":\"owner\"}", "start_date: required.\n"},
        {"set_contract", "{\"person\":2,\"kind\":\"part_time\",\"start_date\":\"2026-10-01\"}", "daily_hours: required.\n"},
        {"set_contract", "{\"person\":2,\"kind\":\"owner\",\"start_date\":\"2026-10-01\",\"daily_hours\":4}",
         k_hours_by_kind},
        {"set_contract", "{\"person\":2,\"kind\":\"full_time\",\"start_date\":\"2026-10-01\",\"daily_hours\":4}",
         k_hours_by_kind},
        {"set_contract", "{\"person\":2,\"kind\":\"part_time\",\"start_date\":\"2026-10-01\",\"daily_hours\":8}",
         k_hours_by_kind},
        {"set_contract", "{\"person\":2,\"kind\":\"civil\",\"start_date\":\"2026-10-01\",\"reference_months\":1}",
         "reference_months: give 0 for owner or civil.\n"},
        {"set_contract",
         "{\"person\":2,\"kind\":\"part_time\",\"start_date\":\"2026-10-01\",\"daily_hours\":4,\"reference_months\":1}",
         "period_start: required with reference_months above 0.\n"},
        {"set_contract",
         "{\"person\":2,\"kind\":\"part_time\",\"start_date\":\"2026-10-01\",\"daily_hours\":4,\"period_start\":"
         "\"2026-11\"}",
         "period_start: only with reference_months above 0.\n"},
    };
    run_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_set_role_arguments(ctest_t *test) {
    static const case_t cases[] = {
        {"set_role", "{}", "position: required.\n"},
        {"set_role", "{\"position\":\"Bar\"}", "role: required.\n"},
        {"set_role", "{\"position\":\"Kitchen\",\"role\":\"cook\"}",
         "position: give a position name from shifts list_positions.\n"},
        {"set_role", "{\"position\":\"\",\"role\":\"bar\"}",
         "position: give a position name from shifts list_positions.\n"},
        {"set_role", "{\"position\":\"BAR\",\"role\":\"cook\"}", "role: give bar, door or none.\n"},
        {"set_role", "{\"position\":\"Bar\",\"role\":2}", "role: give bar, door or none.\n"},
    };
    run_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_report_arguments(ctest_t *test) {
    static const case_t cases[] = {
        {"get_labour_report", "{\"month\":\"2026-13\"}", "month: give a month as YYYY-MM.\n"},
        {"get_labour_report", "{\"month\":\"1999-12\"}", "month: give a month as YYYY-MM.\n"},
        {"get_labour_report", "{\"to_month\":\"2026\"}", "to_month: give a month as YYYY-MM.\n"},
        {"get_labour_report", "{\"person\":\"x@example.test\"}", "person: give a person id or email from people.\n"},
        {"get_labour_report", "{\"offset\":8193}", "offset: give a whole number from 0 to 8192.\n"},
        {"get_labour_report", "{\"offset\":-1}", "offset: give a whole number from 0 to 8192.\n"},
        {"get_labour_report", "{\"month\":\"2026-11\",\"to_month\":\"2026-10\"}", "to_month: must not be before month.\n"},
        {"get_labour_report", "{\"month\":\"2026-11\",\"to_month\":\"2027-03\"}",
         "to_month: give at most four months from month.\n"},
        {"get_labour_report", "{\"month\":\"2026-11\",\"to_month\":\"2026-10\",\"offset\":9000}",
         "offset: give a whole number from 0 to 8192.\n"},
    };
    run_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_coverage_arguments(ctest_t *test) {
    static const case_t cases[] = {
        {"get_staff_coverage", "{\"date\":\"2026-11-31\"}", "date: give a date as YYYY-MM-DD between 2000-01-01 and "
                                                           "2099-12-31.\n"},
        {"get_staff_coverage", "{\"date\":\"2026-11-07\",\"from_date\":\"2026-11-01\"}",
         "date: give either date or from_date and to_date.\n"},
        {"get_staff_coverage", "{\"from_date\":\"2026-11-01\"}", "to_date: required with from_date.\n"},
        {"get_staff_coverage", "{\"to_date\":\"2026-11-01\"}", "from_date: required with to_date.\n"},
        {"get_staff_coverage", "{\"from_date\":\"2026-11-02\",\"to_date\":\"2026-11-01\"}",
         "to_date: must not be before from_date.\n"},
        {"get_staff_coverage", "{\"from_date\":\"2026-11-01\",\"to_date\":\"2026-12-02\"}",
         "to_date: give at most 31 nights from from_date.\n"},
        {"get_staff_coverage", "{\"offset\":1.5}", "offset: give a whole number from 0 to 8192.\n"},
    };
    run_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_approve_and_export_arguments(ctest_t *test) {
    static const case_t cases[] = {
        {"approve_schedule", "{}", "month: required.\n"},
        {"approve_schedule", "{\"month\":\"12-2026\"}", "month: give a month as YYYY-MM.\n"},
        {"export_schedule", "{}", "month: required.\n"},
        {"export_schedule", "{\"part\":\"hours\"}", "month: required.\n"},
        {"export_schedule", "{\"month\":\"2026-11\"}", "part: required.\n"},
        {"export_schedule", "{\"month\":\"2026-11\",\"part\":\"pay\"}", "part: give schedule or hours.\n"},
        {"export_schedule", "{\"month\":\"2026-11\",\"part\":\"hours\",\"offset\":\"1\"}",
         "offset: give a whole number from 0 to 8192.\n"},
    };
    run_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_a_range_of_thirty_one_nights_and_four_months_is_accepted(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_STR(test, ltfx_row(ltfx_ok("get_staff_coverage", "{\"from_date\":\"2026-11-01\",\"to_date\":\"2026-12-01\"}"),
                                0),
                 "Coverage 2026-11-01 to 2026-12-01: 0 nights with receipts, 0 fail, 0 incomplete.");
    CHECK_EQ_STR(test, ltfx_row(ltfx_ok("get_labour_report", "{\"month\":\"2026-11\",\"to_month\":\"2027-02\"}"), 0),
                 "Labour report 2026-11 to 2027-02: 0 declared people.");
}

CTEST_SUITE("labourtool_args", {"the_shape_of_the_arguments_comes_first", t_the_shape_of_the_arguments_comes_first},
            {"set_contract_checks_each_argument_in_schema_order", t_set_contract_checks_each_argument_in_schema_order},
            {"set_contract_day_errors_name_the_argument", t_set_contract_day_errors_name_the_argument},
            {"set_contract_requires_and_combines_after_merging", t_set_contract_requires_and_combines_after_merging},
            {"set_role_arguments", t_set_role_arguments}, {"report_arguments", t_report_arguments},
            {"coverage_arguments", t_coverage_arguments},
            {"approve_and_export_arguments", t_approve_and_export_arguments},
            {"a_range_of_thirty_one_nights_and_four_months_is_accepted",
             t_a_range_of_thirty_one_nights_and_four_months_is_accepted})
