#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/staff/labourtool/tests/ltfx.h"

enum { ANA = 1, BAR_A = 2, CAI = 3, BUDGET = 24000, BUSY_NIGHTS = 120 };

static bool shift(unsigned event, const char *night, int hour, int minutes, uint32_t person, bool fixed) {
    ltfx_shift_t record = {event, night, hour, 0, minutes, LTFX_BAR, person, fixed};
    return ltfx_shift(&record);
}

static bool world(void) {
    contracts_contract_t contract = ltfx_contract(BAR_A, CONTRACTS_PART_TIME, "2026-10-01", 240);
    return ltfx_open(ltfx_local("2026-12-02", 10, 0)) && ltfx_person("Ana Petrova", "ana@example.test") == ANA &&
           ltfx_person("Bar A", "bar-a@example.test") == BAR_A && ltfx_person("Cai Sample", "cai@example.test") == CAI &&
           ltfx_put(&contract) && shift(1, "2026-11-06", 22, 480, BAR_A, true) &&
           shift(2, "2026-11-06", 23, 240, CAI, true) && shift(3, "2026-11-13", 20, 300, CAI, true);
}

static void t_the_whole_team_report_lists_people_without_a_contract_apart(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_STR(test, ltfx_ok("get_labour_report", "{\"month\":\"2026-11\"}"),
                 "Labour report 2026-11: 1 declared person.\n"
                 "Schedule 2026-11: not approved.\n"
                 "Bar A (2): part_time 4:00 a day, no summarised time.\n"
                 "Week 2026-11-02:\n"
                 "  Fri 2026-11-06 22:00-06:00 | worked 7:30 | night 7:30 | converted 8:34 | rest before -\n"
                 "  week: 7:30 worked, 8:34 converted; longest rest 118:00\n"
                 "Findings: SHIFT_TOO_LONG Fri 2026-11-06 (rule 1).\n"
                 "Not declared in 2026-11 (shifts by people without a labour contract):\n"
                 "  Cai Sample (3): 2 shifts, 9:00; first 2026-11-06\n");
}

static void t_a_person_without_a_contract_gets_their_findings_and_shifts(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_STR(test, ltfx_ok("get_labour_report", "{\"month\":\"2026-11\",\"person\":\"cai@example.test\"}"),
                 "Labour report 2026-11, Cai Sample (3): not declared in 2026-11.\n"
                 "Schedule 2026-11: not approved.\n"
                 "Findings: NOT_APPROVED 2026-11 (rule 12), NOT_DECLARED Fri 2026-11-06 (rule 10), NOT_DECLARED Fri "
                 "2026-11-13 (rule 10).\n"
                 "Not declared in 2026-11 (shifts by people without a labour contract):\n"
                 "  Cai Sample (3): 2 shifts, 9:00; first 2026-11-06\n");
}

static void t_a_range_with_to_month_shows_each_month_and_the_rest_across_it(ctest_t *test) {
    CHECK(test, world() && shift(4, "2026-10-30", 22, 480, BAR_A, true));
    CHECK_EQ_STR(test, ltfx_ok("get_labour_report", "{\"month\":\"2026-10\",\"to_month\":\"2026-11\",\"person\":2}"),
                 "Labour report 2026-10 to 2026-11, Bar A (2): part_time 4:00 a day, no summarised time.\n"
                 "Schedule 2026-10: not approved.\n"
                 "Schedule 2026-11: not approved.\n"
                 "Week 2026-10-26:\n"
                 "  Fri 2026-10-30 22:00-06:00 | worked 7:30 | night 7:30 | converted 8:34 | rest before -\n"
                 "  week: 7:30 worked, 8:34 converted; longest rest 118:00\n"
                 "Week 2026-11-02:\n"
                 "  Fri 2026-11-06 22:00-06:00 | worked 7:30 | night 7:30 | converted 8:34 | rest before 160:00\n"
                 "  week: 7:30 worked, 8:34 converted; longest rest 118:00\n"
                 "Findings: NOT_APPROVED 2026-10 (rule 12), SHIFT_TOO_LONG Fri 2026-10-30 (rule 1), NOT_APPROVED "
                 "2026-11 (rule 12), SHIFT_TOO_LONG Fri 2026-11-06 (rule 1).\n"
                 "Not declared in 2026-10 to 2026-11 (shifts by people without a labour contract): none.\n");
}

static void t_the_report_defaults_to_the_current_month(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_STR(test, ltfx_ok("get_labour_report", NULL),
                 "Labour report 2026-12: 1 declared person.\n"
                 "Schedule 2026-12: not approved.\n"
                 "Bar A (2): part_time 4:00 a day, no summarised time.\n"
                 "Findings: none.\n"
                 "Not declared in 2026-12 (shifts by people without a labour contract): none.\n");
}

static void t_times_count_as_unconfirmed_only_for_past_nights(ctest_t *test) {
    CHECK(test, world() && shift(5, "2026-12-01", 22, 240, BAR_A, false));
    ltfx_set_now(ltfx_local("2026-12-01", 20, 0));
    CHECK_EQ_STR(test, ltfx_row(ltfx_ok("get_labour_report", "{\"person\":2}"), 3),
                 "  Tue 2026-12-01 22:00-02:00 | worked 4:00 | night 4:00 | converted 4:34 | rest before 592:00 | "
                 "planned, not confirmed");
    CHECK_EQ_STR(test, ltfx_row(ltfx_ok("get_labour_report", "{\"person\":2}"), 5),
                 "Findings: NOT_APPROVED 2026-12 (rule 12).");
    ltfx_set_now(ltfx_local("2026-12-02", 13, 0));
    CHECK_EQ_STR(test, ltfx_row(ltfx_ok("get_labour_report", "{\"person\":2}"), 5),
                 "Findings: NOT_APPROVED 2026-12 (rule 12), TIMES_NOT_CONFIRMED Tue 2026-12-01 (rule 13).");
}

static void t_a_period_that_has_not_ended_says_so_and_has_no_norm_finding(ctest_t *test) {
    contracts_contract_t contract = ltfx_contract(CAI, CONTRACTS_FULL_TIME, "2026-11-01", 480);
    contract.reference_months = 2;
    contract.period_start_day = ltfx_day("2026-11-01");
    CHECK(test, world() && ltfx_put(&contract));
    CHECK_EQ_STR(test, ltfx_ok("get_labour_report", "{\"month\":\"2026-12\",\"person\":3}"),
                 "Labour report 2026-12, Cai Sample (3): full_time 8:00 a day, summarised 2 months from 2026-11.\n"
                 "Schedule 2026-12: not approved.\n"
                 "Period 2026-11-01 to 2026-12-31: norm 328:00 (41 working days x 8:00), converted 9:34, below the "
                 "norm by 318:26 (idle time); the period has not ended.\n"
                 "Findings: none.\n"
                 "Not declared in 2026-12 (shifts by people without a labour contract): none.\n");
}

static bool busy_world(void) {
    contracts_contract_t contract = ltfx_contract(BAR_A, CONTRACTS_PART_TIME, "2026-10-01", 240);
    unsigned night;
    if (!ltfx_open(ltfx_local("2027-03-02", 10, 0)) || ltfx_person("Ana Petrova", "ana@example.test") != ANA) {
        return false;
    }
    if (ltfx_person("Bar A", "bar-a@example.test") != BAR_A || !ltfx_put(&contract)) return false;
    for (night = 0; night < BUSY_NIGHTS; night++) {
        ltfx_shift_t early = {1 + 2 * night, "2026-11-01", 12, 0, 240, LTFX_BAR, BAR_A, true};
        ltfx_shift_t late = {2 + 2 * night, "2026-11-01", 18, 0, 240, LTFX_BAR, BAR_A, true};
        early.hour += (int)night * 24;
        late.hour += (int)night * 24;
        if (!ltfx_shift(&early) || !ltfx_shift(&late)) return false;
    }
    return true;
}

static size_t number_after(const char *text, const char *marker) {
    const char *found = strstr(text, marker);
    size_t value = 0;
    if (found == NULL) return 0;
    for (found += strlen(marker); *found >= '0' && *found <= '9'; found++) value = value * 10u + (size_t)(*found - '0');
    return value;
}

static void t_a_long_report_is_cut_at_the_budget_and_continues_with_offset(ctest_t *test) {
    static const char args[] = "{\"month\":\"2026-11\",\"to_month\":\"2027-02\"}";
    size_t rows, offset, not_shown;
    const char *text;
    CHECK(test, busy_world());
    text = ltfx_ok("get_labour_report", args);
    rows = ltfx_rows(text);
    CHECK(test, ltfx_text_len() <= BUDGET);
    CHECK(test, strstr(text, " more not shown; call again with offset ") != NULL);
    offset = number_after(text, "call again with offset ");
    not_shown = number_after(ltfx_row(text, rows - 1u), "");
    CHECK_EQ_U64(test, offset, rows - 2u);
    CHECK(test, not_shown > 0);
    CHECK_EQ_STR(test, ltfx_row(text, 0), "Labour report 2026-11 to 2027-02: 1 declared person.");
    CHECK(test, ltfx_rows(ltfx_ok("get_labour_report", "{\"month\":\"2026-11\",\"to_month\":\"2027-02\",\"offset\":"
                                                       "8192}")) == 1);
}

static void t_the_next_page_starts_where_the_cut_was(ctest_t *test) {
    char arguments[96] = "{\"month\":\"2026-11\",\"to_month\":\"2027-02\",\"offset\":";
    size_t used = strlen(arguments), offset, not_shown, rows;
    const char *text;
    CHECK(test, busy_world());
    text = ltfx_ok("get_labour_report", "{\"month\":\"2026-11\",\"to_month\":\"2027-02\"}");
    rows = ltfx_rows(text);
    offset = number_after(text, "call again with offset ");
    not_shown = number_after(ltfx_row(text, rows - 1u), "");
    CHECK(test, offset > 100u && offset < 1000u);
    arguments[used++] = (char)('0' + offset / 100u);
    arguments[used++] = (char)('0' + offset / 10u % 10u);
    arguments[used++] = (char)('0' + offset % 10u);
    arguments[used++] = '}';
    arguments[used] = 0;
    text = ltfx_ok("get_labour_report", arguments);
    CHECK(test, strstr(text, "more not shown") == NULL);
    CHECK_EQ_U64(test, ltfx_rows(text), 1u + not_shown);
    CHECK_EQ_STR(test, ltfx_row(text, ltfx_rows(text) - 1u),
                 "Not declared in 2026-11 to 2027-02 (shifts by people without a labour contract): none.");
}

CTEST_SUITE("labourtool_report",
            {"the_whole_team_report_lists_people_without_a_contract_apart",
             t_the_whole_team_report_lists_people_without_a_contract_apart},
            {"a_person_without_a_contract_gets_their_findings_and_shifts",
             t_a_person_without_a_contract_gets_their_findings_and_shifts},
            {"a_range_with_to_month_shows_each_month_and_the_rest_across_it",
             t_a_range_with_to_month_shows_each_month_and_the_rest_across_it},
            {"the_report_defaults_to_the_current_month", t_the_report_defaults_to_the_current_month},
            {"times_count_as_unconfirmed_only_for_past_nights", t_times_count_as_unconfirmed_only_for_past_nights},
            {"a_period_that_has_not_ended_says_so_and_has_no_norm_finding",
             t_a_period_that_has_not_ended_says_so_and_has_no_norm_finding},
            {"a_long_report_is_cut_at_the_budget_and_continues_with_offset",
             t_a_long_report_is_cut_at_the_budget_and_continues_with_offset},
            {"the_next_page_starts_where_the_cut_was", t_the_next_page_starts_where_the_cut_was})
