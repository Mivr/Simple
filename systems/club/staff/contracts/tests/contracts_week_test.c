#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/club/staff/contracts/tests/cfx.h"

enum { EVENING_MINUTES = 480, WEEK_DAYS = 7 };

static contracts_finding_t g_found[CFX_FINDINGS_CAP];

static bool summarised_from(uint32_t person, const char *period_month) {
    contracts_contract_t contract = cfx_summarised(person, "2026-09-01", period_month);
    return cfx_put(&contract);
}

static bool shift(unsigned event, const char *night, int hour, int minute, int minutes, uint32_t person) {
    cfx_shift_t record = {event, night, hour, minute, minutes, CFX_BAR, person, true};
    return cfx_shift(&record);
}

static bool evenings(unsigned first_event, const char *first_night, int count, uint32_t person) {
    int index;
    bool all = true;
    for (index = 0; index < count; index++) {
        int64_t start = cfx_at(first_night, 18, 0) + (int64_t)index * CFX_DAY;
        all = all && cfx_shift_at(first_event + (unsigned)index, start, start + EVENING_MINUTES * 60, CFX_BAR,
                                  person, true);
    }
    return all;
}

static const contracts_finding_t *of_person(size_t count, uint8_t rule, uint32_t person) {
    size_t index;
    for (index = 0; index < count; index++) {
        if (g_found[index].rule == rule && g_found[index].person == person) return &g_found[index];
    }
    return NULL;
}

static void t_a_week_across_the_new_year_sums_both_years(ctest_t *test) {
    const contracts_finding_t *long_week;
    size_t count;
    CHECK(test, cfx_open() && summarised_from(CFX_BEN, "2026-12"));
    CHECK(test, evenings(1, "2026-12-28", WEEK_DAYS, CFX_BEN));
    count = cfx_findings("2026-12-28", "2027-01-03", g_found);
    long_week = of_person(count, CONTRACTS_RULE_WEEK_TOO_LONG, CFX_BEN);
    CHECK(test, long_week != NULL);
    CHECK_EQ_I64(test, long_week->night, cfx_day("2027-01-03"));
    CHECK_EQ_I64(test, long_week->value, WEEK_DAYS * 484);
    CHECK_EQ_I64(test, eutime_week_monday(long_week->night), cfx_day("2026-12-28"));
    CHECK_EQ_U64(test, cfx_count_rule(g_found, count, CONTRACTS_RULE_WEEK_TOO_LONG), 1);
    CHECK_EQ_U64(test, cfx_count_rule(g_found, count, CONTRACTS_RULE_WEEKLY_REST_SHORT), 1);
}

static void t_a_week_across_two_months_is_judged_once(ctest_t *test) {
    size_t count;
    CHECK(test, cfx_open() && summarised_from(CFX_BEN, "2026-11"));
    CHECK(test, evenings(1, "2026-11-30", WEEK_DAYS, CFX_BEN));
    count = cfx_findings("2026-12-01", "2026-12-06", g_found);
    CHECK_EQ_U64(test, cfx_count_rule(g_found, count, CONTRACTS_RULE_WEEK_TOO_LONG), 1);
    CHECK_EQ_I64(test, of_person(count, CONTRACTS_RULE_WEEK_TOO_LONG, CFX_BEN)->value, WEEK_DAYS * 484);
    count = cfx_findings("2026-11-23", "2026-11-30", g_found);
    CHECK_EQ_U64(test, cfx_count_rule(g_found, count, CONTRACTS_RULE_WEEK_TOO_LONG), 0);
}

static void t_a_shift_of_the_week_before_shortens_the_weekly_rest(ctest_t *test) {
    const contracts_finding_t *rest;
    size_t count;
    CHECK(test, cfx_open() && summarised_from(CFX_BEN, "2026-11") && summarised_from(CFX_CAI, "2026-11"));
    CHECK(test, evenings(1, "2026-11-10", 6, CFX_BEN) && evenings(11, "2026-11-10", 6, CFX_CAI));
    CHECK(test, shift(20, "2026-11-08", 23, 0, EVENING_MINUTES, CFX_BEN));
    count = cfx_findings("2026-11-09", "2026-11-15", g_found);
    rest = of_person(count, CONTRACTS_RULE_WEEKLY_REST_SHORT, CFX_BEN);
    CHECK(test, rest != NULL);
    CHECK_EQ_I64(test, rest->value, 35 * 60);
    CHECK_EQ_I64(test, rest->night, cfx_day("2026-11-15"));
    CHECK(test, of_person(count, CONTRACTS_RULE_WEEKLY_REST_SHORT, CFX_CAI) == NULL);
}

static bool weekend_gap(unsigned first_event, const char *monday, const char *saturday, const char *sunday) {
    return evenings(first_event, monday, 5, CFX_BEN) && shift(first_event + 5, saturday, 4, 0, 480, CFX_BEN) &&
           shift(first_event + 6, sunday, 23, 30, 120, CFX_BEN);
}

static void t_the_autumn_clock_change_adds_an_hour_to_the_weekly_rest(ctest_t *test) {
    size_t count;
    CHECK(test, cfx_open() && summarised_from(CFX_BEN, "2026-10"));
    CHECK(test, weekend_gap(1, "2026-10-19", "2026-10-24", "2026-10-25"));
    count = cfx_findings("2026-10-19", "2026-10-25", g_found);
    CHECK(test, of_person(count, CONTRACTS_RULE_WEEKLY_REST_SHORT, CFX_BEN) == NULL);
    CHECK_EQ_U64(test, cfx_count_rule(g_found, count, CONTRACTS_RULE_REST_SHORT), 1);
}

static void t_the_spring_clock_change_takes_an_hour_from_the_weekly_rest(ctest_t *test) {
    const contracts_finding_t *rest;
    size_t count;
    CHECK(test, cfx_open() && summarised_from(CFX_BEN, "2027-03"));
    CHECK(test, weekend_gap(1, "2027-03-22", "2027-03-27", "2027-03-28"));
    count = cfx_findings("2027-03-22", "2027-03-28", g_found);
    rest = of_person(count, CONTRACTS_RULE_WEEKLY_REST_SHORT, CFX_BEN);
    CHECK(test, rest != NULL);
    CHECK_EQ_I64(test, rest->value, 34 * 60 + 30);
    CHECK_EQ_I64(test, rest->night, cfx_day("2027-03-28"));
}

static void t_a_full_time_night_on_the_autumn_change_is_too_long_by_an_hour(ctest_t *test) {
    contracts_contract_t contract = cfx_contract(CFX_DIA, CONTRACTS_FULL_TIME, "2026-09-01", 480);
    size_t count;
    CHECK(test, cfx_open() && cfx_put(&contract));
    CHECK(test, cfx_shift_at(1, cfx_at("2026-10-17", 22, 0), cfx_at("2026-10-18", 6, 0), CFX_BAR, CFX_DIA, true));
    CHECK(test, cfx_shift_at(2, cfx_at("2026-10-24", 22, 0), cfx_at("2026-10-25", 6, 0), CFX_BAR, CFX_DIA, true));
    count = cfx_findings("2026-10-12", "2026-10-25", g_found);
    CHECK_EQ_U64(test, cfx_count_rule(g_found, count, CONTRACTS_RULE_SHIFT_TOO_LONG), 1);
    CHECK_EQ_I64(test, of_person(count, CONTRACTS_RULE_SHIFT_TOO_LONG, CFX_DIA)->night, cfx_day("2026-10-24"));
    CHECK_EQ_I64(test, of_person(count, CONTRACTS_RULE_SHIFT_TOO_LONG, CFX_DIA)->value, 510);
}

CTEST_SUITE("contracts_week",
    {"a_week_across_the_new_year_sums_both_years", t_a_week_across_the_new_year_sums_both_years},
    {"a_week_across_two_months_is_judged_once", t_a_week_across_two_months_is_judged_once},
    {"a_shift_of_the_week_before_shortens_the_weekly_rest", t_a_shift_of_the_week_before_shortens_the_weekly_rest},
    {"the_autumn_clock_change_adds_an_hour_to_the_weekly_rest",
     t_the_autumn_clock_change_adds_an_hour_to_the_weekly_rest},
    {"the_spring_clock_change_takes_an_hour_from_the_weekly_rest",
     t_the_spring_clock_change_takes_an_hour_from_the_weekly_rest},
    {"a_full_time_night_on_the_autumn_change_is_too_long_by_an_hour",
     t_a_full_time_night_on_the_autumn_change_is_too_long_by_an_hour})
