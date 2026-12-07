#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/contracts/tests/contracts_bench.h"

enum { NIGHT_MINUTES = 480, DAY_MINUTES = 360 };

static contracts_finding g_found[BENCH_FINDINGS_CAP];

static bool summarised(uint32_t person) {
    staff_contract contract = bench_summarised(person, "2026-10-15", "2026-11");
    return contracts_bench_put(&contract);
}

typedef struct shift_window {
    int hour;
    int minutes;
    bool fixed;
} shift_window;

static bool shift(unsigned event, const char *night, shift_window window, uint32_t person) {
    bench_shift_spec record = {event, night, window.hour, 0, window.minutes, BENCH_BAR, person, window.fixed};
    return bench_shift(&record);
}

static bool night_shift(unsigned event, const char *night, uint32_t person) {
    return shift(event, night, (shift_window){22, NIGHT_MINUTES, true}, person);
}

static size_t rule_of_person(size_t count, uint8_t rule, uint32_t person) {
    size_t index, total = 0;
    for (index = 0; index < count; index++) {
        if (g_found[index].rule == rule && g_found[index].person == person) total++;
    }
    return total;
}

static void t_a_shift_over_twelve_hours_breaks_rule_1_with_summarised_time(ctest_t *test) {
    size_t count;
    CHECK(test, bench_scene() && summarised(BENCH_BEN));
    CHECK(test, shift(1, "2026-11-10", (shift_window){12, 780, true}, BENCH_BEN));
    CHECK(test, shift(2, "2026-11-12", (shift_window){12, 750, true}, BENCH_BEN));
    count = bench_findings("2026-11-01", "2026-11-29", g_found);
    CHECK_EQ_U64(test, bench_count_rule(g_found, count, CONTRACTS_RULE_SHIFT_TOO_LONG), 1);
    CHECK_EQ_I64(test, bench_rule(g_found, count, CONTRACTS_RULE_SHIFT_TOO_LONG)->night, contracts_bench_day("2026-11-10"));
    CHECK_EQ_I64(test, bench_rule(g_found, count, CONTRACTS_RULE_SHIFT_TOO_LONG)->value, 750);
    CHECK_EQ_U64(test, bench_rule(g_found, count, CONTRACTS_RULE_SHIFT_TOO_LONG)->position, BENCH_BAR);
    CHECK_EQ_U64(test, bench_rule(g_found, count, CONTRACTS_RULE_SHIFT_TOO_LONG)->event_first, 0x0001E7u);
}

static void t_without_summarised_time_rule_1_is_the_daily_hours(ctest_t *test) {
    staff_contract contract = bench_contract(BENCH_CAI, STAFF_KIND_PART_TIME, "2026-10-15", BENCH_PART_DAILY);
    size_t count;
    CHECK(test, bench_scene() && contracts_bench_put(&contract));
    CHECK(test, shift(1, "2026-11-10", (shift_window){12, 300, true}, BENCH_CAI));
    CHECK(test, shift(2, "2026-11-12", (shift_window){12, 240, true}, BENCH_CAI));
    count = bench_findings("2026-11-01", "2026-11-29", g_found);
    CHECK_EQ_U64(test, bench_count_rule(g_found, count, CONTRACTS_RULE_SHIFT_TOO_LONG), 1);
    CHECK_EQ_I64(test, bench_rule(g_found, count, CONTRACTS_RULE_SHIFT_TOO_LONG)->value, 300);
}

static void t_less_than_twelve_hours_of_rest_breaks_rule_2(ctest_t *test) {
    size_t count;
    CHECK(test, bench_scene() && summarised(BENCH_BEN) && summarised(BENCH_CAI));
    CHECK(test, night_shift(1, "2026-11-06", BENCH_BEN) && shift(2, "2026-11-07", (shift_window){17, 300, true}, BENCH_BEN));
    CHECK(test, night_shift(3, "2026-11-06", BENCH_CAI) && shift(4, "2026-11-07", (shift_window){18, 300, true}, BENCH_CAI));
    count = bench_findings("2026-11-01", "2026-11-29", g_found);
    CHECK_EQ_U64(test, rule_of_person(count, CONTRACTS_RULE_REST_SHORT, BENCH_BEN), 1);
    CHECK_EQ_U64(test, rule_of_person(count, CONTRACTS_RULE_REST_SHORT, BENCH_CAI), 0);
    CHECK_EQ_I64(test, bench_rule(g_found, count, CONTRACTS_RULE_REST_SHORT)->value, 660);
    CHECK_EQ_I64(test, bench_rule(g_found, count, CONTRACTS_RULE_REST_SHORT)->night, contracts_bench_day("2026-11-07"));
}

static void t_a_week_without_36_hours_of_rest_breaks_rules_3_and_4(ctest_t *test) {
    static const char *const nights[] = {"2026-11-02", "2026-11-03", "2026-11-04", "2026-11-05",
                                         "2026-11-06", "2026-11-07", "2026-11-08"};
    size_t count, index;
    bool all = true;
    CHECK(test, bench_scene() && summarised(BENCH_BEN) && summarised(BENCH_CAI));
    for (index = 0; index < 7; index++) all = all && shift(10 + (unsigned)index, nights[index], (shift_window){18, 480, true}, BENCH_BEN);
    all = all && night_shift(1, "2026-11-02", BENCH_CAI) && night_shift(2, "2026-11-04", BENCH_CAI);
    CHECK(test, all && night_shift(3, "2026-11-06", BENCH_CAI));
    count = bench_findings("2026-11-01", "2026-11-29", g_found);
    CHECK_EQ_U64(test, rule_of_person(count, CONTRACTS_RULE_WEEKLY_REST_SHORT, BENCH_BEN), 1);
    CHECK_EQ_I64(test, bench_rule(g_found, count, CONTRACTS_RULE_WEEKLY_REST_SHORT)->value, 18 * 60);
    CHECK_EQ_I64(test, bench_rule(g_found, count, CONTRACTS_RULE_WEEKLY_REST_SHORT)->night, contracts_bench_day("2026-11-08"));
    CHECK_EQ_U64(test, rule_of_person(count, CONTRACTS_RULE_WEEK_TOO_LONG, BENCH_BEN), 1);
    CHECK_EQ_I64(test, bench_rule(g_found, count, CONTRACTS_RULE_WEEK_TOO_LONG)->value, 7 * 484);
    CHECK_EQ_U64(test, rule_of_person(count, CONTRACTS_RULE_WEEKLY_REST_SHORT, BENCH_CAI), 0);
    CHECK_EQ_U64(test, rule_of_person(count, CONTRACTS_RULE_WEEK_TOO_LONG, BENCH_CAI), 0);
}

static void t_a_period_below_its_norm_is_rule_6_once_it_is_in_the_range(ctest_t *test) {
    size_t count;
    CHECK(test, bench_scene() && summarised(BENCH_BEN));
    CHECK(test, night_shift(1, "2026-11-06", BENCH_BEN) && night_shift(2, "2026-11-07", BENCH_BEN));
    count = bench_findings("2026-11-01", "2026-11-29", g_found);
    CHECK_EQ_U64(test, bench_count_rule(g_found, count, CONTRACTS_RULE_BELOW_NORM), 0);
    count = bench_findings("2026-11-01", "2026-11-30", g_found);
    CHECK_EQ_U64(test, bench_count_rule(g_found, count, CONTRACTS_RULE_BELOW_NORM), 1);
    CHECK_EQ_I64(test, bench_rule(g_found, count, CONTRACTS_RULE_BELOW_NORM)->value, 2 * 514 - 21 * 240);
    CHECK_EQ_I64(test, bench_rule(g_found, count, CONTRACTS_RULE_BELOW_NORM)->night, contracts_bench_day("2026-11-30"));
    CHECK_EQ_U64(test, bench_count_rule(g_found, count, CONTRACTS_RULE_ABOVE_NORM), 0);
}

static void t_a_period_above_its_norm_is_rule_5(ctest_t *test) {
    static const char *const nights[] = {"2026-11-01", "2026-11-03", "2026-11-05", "2026-11-07",
                                         "2026-11-09", "2026-11-11", "2026-11-13", "2026-11-15",
                                         "2026-11-17", "2026-11-19", "2026-11-21"};
    size_t count, index;
    bool all = true;
    CHECK(test, bench_scene() && summarised(BENCH_CAI));
    for (index = 0; index < 11; index++) all = all && night_shift(20 + (unsigned)index, nights[index], BENCH_CAI);
    CHECK(test, all);
    count = bench_findings("2026-11-01", "2026-11-30", g_found);
    CHECK_EQ_U64(test, bench_count_rule(g_found, count, CONTRACTS_RULE_ABOVE_NORM), 1);
    CHECK_EQ_I64(test, bench_rule(g_found, count, CONTRACTS_RULE_ABOVE_NORM)->value, 11 * 514 - 21 * 240);
    CHECK_EQ_U64(test, bench_count_rule(g_found, count, CONTRACTS_RULE_WEEK_TOO_LONG), 0);
    CHECK_EQ_U64(test, bench_count_rule(g_found, count, CONTRACTS_RULE_WEEKLY_REST_SHORT), 0);
    CHECK_EQ_U64(test, bench_count_rule(g_found, count, CONTRACTS_RULE_REST_SHORT), 0);
}

static void t_a_shift_after_the_contract_ended_is_rule_7(ctest_t *test) {
    staff_contract contract = bench_summarised(BENCH_BEN, "2026-10-15", "2026-11");
    size_t count;
    contract.end_day = contracts_bench_day("2026-11-30");
    CHECK(test, bench_scene() && contracts_bench_put(&contract));
    CHECK(test, night_shift(1, "2026-11-28", BENCH_BEN) && night_shift(2, "2026-12-05", BENCH_BEN));
    count = bench_findings("2026-11-01", "2026-12-06", g_found);
    CHECK_EQ_U64(test, bench_count_rule(g_found, count, CONTRACTS_RULE_OUTSIDE_CONTRACT), 1);
    CHECK_EQ_I64(test, bench_rule(g_found, count, CONTRACTS_RULE_OUTSIDE_CONTRACT)->night, contracts_bench_day("2026-12-05"));
    CHECK_EQ_U64(test, bench_count_rule(g_found, count, CONTRACTS_RULE_NOT_DECLARED), 0);
}

static void t_night_work_without_a_medical_check_is_rule_8(ctest_t *test) {
    staff_contract contract = bench_summarised(BENCH_BEN, "2026-10-15", "2026-11");
    size_t count;
    contract.medical_day = 0;
    CHECK(test, bench_scene() && contracts_bench_put(&contract));
    CHECK(test, night_shift(1, "2026-11-06", BENCH_BEN) && shift(2, "2026-11-10", (shift_window){12, DAY_MINUTES, true}, BENCH_BEN));
    count = bench_findings("2026-11-01", "2026-11-29", g_found);
    CHECK_EQ_U64(test, bench_count_rule(g_found, count, CONTRACTS_RULE_NO_MEDICAL), 1);
    CHECK_EQ_I64(test, bench_rule(g_found, count, CONTRACTS_RULE_NO_MEDICAL)->night, contracts_bench_day("2026-11-06"));
    CHECK_EQ_I64(test, bench_rule(g_found, count, CONTRACTS_RULE_NO_MEDICAL)->value, 450);
}

static void t_a_shift_before_the_register_day_is_rule_9(ctest_t *test) {
    staff_contract contract = bench_summarised(BENCH_BEN, "2026-10-15", "2026-11");
    staff_contract later = bench_summarised(BENCH_CAI, "2026-10-15", "2026-11");
    size_t count;
    contract.register_day = contracts_bench_day("2026-11-07");
    later.register_day = 0;
    CHECK(test, bench_scene() && contracts_bench_put(&contract) && contracts_bench_put(&later));
    CHECK(test, night_shift(1, "2026-11-06", BENCH_BEN) && night_shift(2, "2026-11-07", BENCH_BEN));
    CHECK(test, night_shift(3, "2026-11-12", BENCH_CAI));
    count = bench_findings("2026-11-01", "2026-11-29", g_found);
    CHECK_EQ_U64(test, rule_of_person(count, CONTRACTS_RULE_NOT_REGISTERED, BENCH_BEN), 1);
    CHECK_EQ_I64(test, bench_rule(g_found, count, CONTRACTS_RULE_NOT_REGISTERED)->night, contracts_bench_day("2026-11-06"));
    CHECK_EQ_U64(test, rule_of_person(count, CONTRACTS_RULE_NOT_REGISTERED, BENCH_CAI), 1);
}

static void t_people_without_an_employment_record_are_rules_10_and_11(ctest_t *test) {
    staff_contract civil = bench_contract(BENCH_EVA, STAFF_KIND_CIVIL, "2026-10-01", 0);
    staff_contract owner = bench_contract(BENCH_ANA, STAFF_KIND_OWNER, "2025-03-01", 0);
    size_t count;
    CHECK(test, bench_scene() && contracts_bench_put(&civil) && contracts_bench_put(&owner));
    CHECK(test, night_shift(1, "2026-11-06", BENCH_DIA) && night_shift(2, "2026-11-06", BENCH_EVA));
    CHECK(test, night_shift(3, "2026-11-06", BENCH_ANA));
    count = bench_findings("2026-11-06", "2026-11-06", g_found);
    CHECK_EQ_U64(test, rule_of_person(count, CONTRACTS_RULE_NOT_DECLARED, BENCH_DIA), 1);
    CHECK_EQ_U64(test, rule_of_person(count, CONTRACTS_RULE_CIVIL_ON_SHIFT, BENCH_EVA), 1);
    CHECK_EQ_U64(test, rule_of_person(count, CONTRACTS_RULE_NOT_DECLARED, BENCH_EVA), 0);
    CHECK_EQ_U64(test, rule_of_person(count, CONTRACTS_RULE_NOT_DECLARED, BENCH_ANA), 0);
    CHECK_EQ_U64(test, bench_count_rule(g_found, count, CONTRACTS_RULE_NOT_APPROVED), 1);
    CHECK_EQ_U64(test, count, 3);
}

static void t_a_shift_whose_times_nobody_fixed_is_rule_13(ctest_t *test) {
    staff_contract owner = bench_contract(BENCH_ANA, STAFF_KIND_OWNER, "2025-03-01", 0);
    size_t count;
    CHECK(test, bench_scene() && contracts_bench_put(&owner));
    CHECK(test, shift(1, "2026-11-06", (shift_window){22, NIGHT_MINUTES, false}, BENCH_ANA));
    CHECK(test, shift(2, "2026-11-08", (shift_window){22, NIGHT_MINUTES, true}, BENCH_ANA));
    count = bench_findings("2026-11-01", "2026-11-29", g_found);
    CHECK_EQ_U64(test, count, 2);
    CHECK_EQ_U64(test, bench_count_rule(g_found, count, CONTRACTS_RULE_TIMES_NOT_CONFIRMED), 1);
    CHECK_EQ_I64(test, bench_rule(g_found, count, CONTRACTS_RULE_TIMES_NOT_CONFIRMED)->night, contracts_bench_day("2026-11-06"));
    CHECK_EQ_U64(test, bench_count_rule(g_found, count, CONTRACTS_RULE_NOT_APPROVED), 1);
}

static bool ordered(size_t count) {
    size_t index;
    for (index = 1; index < count; index++) {
        const contracts_finding *left = &g_found[index - 1], *right = &g_found[index];
        if (left->night > right->night) return false;
        if (left->night == right->night && left->person > right->person) return false;
        if (left->night == right->night && left->person == right->person && left->rule > right->rule) return false;
    }
    return true;
}

static void t_findings_come_in_night_person_rule_order_and_a_cut_keeps_the_top(ctest_t *test) {
    contracts_finding first[2];
    contracts_world world = contracts_bench_world();
    contracts_range range = {contracts_bench_day("2026-11-01"), contracts_bench_day("2026-11-30")};
    contracts_found found = {.items = first, .cap = 2};
    size_t count;
    CHECK(test, bench_scene() && summarised(BENCH_BEN));
    CHECK(test, shift(1, "2026-11-10", (shift_window){10, 780, false}, BENCH_DIA) && night_shift(2, "2026-11-06", BENCH_DIA));
    CHECK(test, night_shift(3, "2026-11-06", BENCH_BEN) && shift(4, "2026-11-07", (shift_window){17, 300, false}, BENCH_BEN));
    count = bench_findings("2026-11-01", "2026-11-30", g_found);
    CHECK(test, count >= 6);
    CHECK(test, ordered(count));
    CHECK_EQ_U64(test, contracts_findings(&world, &range, &found), 2);
    CHECK_EQ_U64(test, found.matched, count);
    CHECK_EQ_MEM(test, first, sizeof first, g_found, sizeof first);
    CHECK_EQ_U64(test, g_found[0].rule, CONTRACTS_RULE_NOT_APPROVED);
}

CTEST_SUITE("contracts_findings",
    {"a_shift_over_twelve_hours_breaks_rule_1_with_summarised_time",
     t_a_shift_over_twelve_hours_breaks_rule_1_with_summarised_time},
    {"without_summarised_time_rule_1_is_the_daily_hours", t_without_summarised_time_rule_1_is_the_daily_hours},
    {"less_than_twelve_hours_of_rest_breaks_rule_2", t_less_than_twelve_hours_of_rest_breaks_rule_2},
    {"a_week_without_36_hours_of_rest_breaks_rules_3_and_4", t_a_week_without_36_hours_of_rest_breaks_rules_3_and_4},
    {"a_period_below_its_norm_is_rule_6_once_it_is_in_the_range",
     t_a_period_below_its_norm_is_rule_6_once_it_is_in_the_range},
    {"a_period_above_its_norm_is_rule_5", t_a_period_above_its_norm_is_rule_5},
    {"a_shift_after_the_contract_ended_is_rule_7", t_a_shift_after_the_contract_ended_is_rule_7},
    {"night_work_without_a_medical_check_is_rule_8", t_night_work_without_a_medical_check_is_rule_8},
    {"a_shift_before_the_register_day_is_rule_9", t_a_shift_before_the_register_day_is_rule_9},
    {"people_without_an_employment_record_are_rules_10_and_11",
     t_people_without_an_employment_record_are_rules_10_and_11},
    {"a_shift_whose_times_nobody_fixed_is_rule_13", t_a_shift_whose_times_nobody_fixed_is_rule_13},
    {"findings_come_in_night_person_rule_order_and_a_cut_keeps_the_top",
     t_findings_come_in_night_person_rule_order_and_a_cut_keeps_the_top})
