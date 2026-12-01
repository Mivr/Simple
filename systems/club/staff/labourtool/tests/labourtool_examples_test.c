#include "ctest/ctest.h"
#include "systems/club/staff/labourtool/tests/ltfx.h"

enum { ANA = 3, BAR_A = 12, BAR_B = 13, DOOR_C = 14, FILLERS_BEFORE_ANA = 2, FILLERS_AFTER_ANA = 8 };

static const char k_owner_args[] = "{\"person\":3,\"kind\":\"owner\",\"start_date\":\"2025-03-01\"}";

static const char k_add_args[] =
    "{\"person\":12,\"kind\":\"part_time\",\"daily_hours\":4,\"start_date\":\"2026-10-15\","
    "\"reference_months\":1,\"period_start\":\"2026-11\",\"break_minutes\":30,\"register_date\":\"2026-10-14\","
    "\"medical_date\":\"2026-10-10\",\"night_worker\":true}";

static const char k_added_2[] =
    "Added contract 2 for Bar A (12).\n"
    "Contract 2 | Bar A (12) | part_time | 4:00 a day | summarised 1 month from 2026-11 | 2026-10-15 to open | "
    "register 2026-10-14 | medical 2026-10-10 | night worker | break 30 min\n";

static const char k_list[] =
    "Contracts: 2.\n"
    "Contract 1 | Ana Petrova (3) | owner | no daily hours | no summarised time | 2025-03-01 to open | register not "
    "yet | medical none\n"
    "Contract 2 | Bar A (12) | part_time | 4:00 a day | summarised 1 month from 2026-11 | 2026-10-15 to open | "
    "register 2026-10-14 | medical 2026-10-10 | night worker | break 30 min\n"
    "Positions: bar Bar; door Door; others not counted.\n";

static const char k_report[] =
    "Labour report 2026-11, Bar A (12): part_time 4:00 a day, summarised 1 month from 2026-11.\n"
    "Schedule 2026-11: approved 2026-10-28 by Ana Petrova; unchanged since.\n"
    "Week 2026-11-02:\n"
    "  Fri 2026-11-06 22:00-06:00 | worked 7:30 | night 7:30 | converted 8:34 | rest before -\n"
    "  Sat 2026-11-07 22:00-06:00 | worked 7:30 | night 7:30 | converted 8:34 | rest before 16:00 | planned, not "
    "confirmed\n"
    "  week: 15:00 worked, 17:08 converted; longest rest 118:00\n"
    "Period 2026-11-01 to 2026-11-30: norm 84:00 (21 working days x 4:00), converted 17:08, below the norm by 66:52 "
    "(idle time).\n"
    "Findings: TIMES_NOT_CONFIRMED Sat 2026-11-07 (rule 13), BELOW_NORM period 2026-11-01 to 2026-11-30 (rule 6).\n"
    "Not declared in 2026-11 (shifts by people without a labour contract): none.\n";

static const char k_export[] =
    "person;contract;date;start;end;position;worked;night;converted;approved_on\n"
    "Bar A;2;2026-11-06;22:00;06:00;Bar;7:30;7:30;8:34;2026-10-28\n"
    "Bar A;2;2026-11-07;22:00;06:00;Bar;7:30;7:30;8:34;2026-10-28\n";

static const char k_coverage[] =
    "Night 2026-11-07 (Saturday): bar 1168.00 EUR in 135 receipts, door 768.00 EUR in 96 receipts. Fails: load at "
    "01:00 (bar).\n"
    "Bar: fails.\n"
    "Bar  | 23:00 39 rc 310.50 | 1 declared | ok\n"
    "Bar  | 00:00 44 rc 402.00 | 1 declared | ok\n"
    "Bar  | 01:00 52 rc 455.50 | 1 declared, 1 not declared | load: needs 2 declared\n"
    "Bar turnover per declared staff-hour: 155.73 EUR (7:30 declared hours): ok.\n"
    "Door: ok.\n"
    "Door | 23:00 60 rc 480.00 | 2 declared | ok\n"
    "Door | 00:00 36 rc 288.00 | 1 declared | ok\n";

static bool people_ready(void) {
    return ltfx_fillers(FILLERS_BEFORE_ANA) == ANA - 1 && ltfx_person("Ana Petrova", "ana@example.test") == ANA &&
           ltfx_fillers(FILLERS_AFTER_ANA) == BAR_A - 1 && ltfx_person("Bar A", "bar-a@example.test") == BAR_A;
}

static bool shift(unsigned event, const char *night, int hour, int minutes, uint8_t position, uint32_t person,
                  bool fixed) {
    ltfx_shift_t record = {event, night, hour, 0, minutes, position, person, fixed};
    return ltfx_shift(&record);
}

static void t_the_owner_record_is_added(ctest_t *test) {
    CHECK(test, ltfx_open(ltfx_local("2026-10-20", 12, 0)) && people_ready());
    CHECK_EQ_STR(test, ltfx_ok("set_contract", k_owner_args),
                 "Added contract 1 for Ana Petrova (3).\nContract 1 | Ana Petrova (3) | owner | no daily hours | no "
                 "summarised time | 2025-03-01 to open | register not yet | medical none\n");
}

static void t_set_contract_example(ctest_t *test) {
    CHECK(test, ltfx_open(ltfx_local("2026-10-20", 12, 0)) && people_ready());
    CHECK(test, ltfx_rows(ltfx_ok("set_contract", k_owner_args)) == 2);
    CHECK_EQ_STR(test, ltfx_ok("set_contract", k_add_args), k_added_2);
}

static bool example_world(void) {
    return ltfx_open(ltfx_local("2026-10-20", 12, 0)) && people_ready() &&
           ltfx_rows(ltfx_ok("set_contract", k_owner_args)) == 2 &&
           ltfx_rows(ltfx_ok("set_contract", k_add_args)) == 2 &&
           ltfx_rows(ltfx_ok("set_role", "{\"position\":\"Door\",\"role\":\"door\"}")) == 2;
}

static void t_set_role_and_list_examples(ctest_t *test) {
    CHECK(test, example_world());
    CHECK_EQ_STR(test, ltfx_ok("set_role", "{\"position\":\"bar\",\"role\":\"bar\"}"),
                 "Shifts of Bar now count as bar staff.\nPositions: bar Bar; door Door; others not counted.\n");
    CHECK_EQ_STR(test, ltfx_ok("list_contracts", "{}"), k_list);
}

static bool approved_november(void) {
    if (!example_world() || ltfx_rows(ltfx_ok("set_role", "{\"position\":\"bar\",\"role\":\"bar\"}")) != 2) return false;
    if (!shift(1, "2026-11-06", 22, 480, LTFX_BAR, BAR_A, true)) return false;
    if (!shift(2, "2026-11-07", 22, 480, LTFX_BAR, BAR_A, false)) return false;
    ltfx_set_now(ltfx_local("2026-10-28", 18, 0));
    ltfx_set_caller(ANA);
    return ltfx_rows(ltfx_ok("approve_schedule", "{\"month\":\"2026-11\"}")) == 1;
}

static void t_report_example(ctest_t *test) {
    CHECK(test, approved_november());
    ltfx_set_now(ltfx_local("2026-12-02", 11, 0));
    CHECK_EQ_STR(test, ltfx_ok("get_labour_report", "{\"month\":\"2026-11\",\"person\":12}"), k_report);
}

static void t_export_schedule_example(ctest_t *test) {
    CHECK(test, approved_november());
    ltfx_set_now(ltfx_local("2026-12-02", 11, 0));
    CHECK_EQ_STR(test, ltfx_ok("export_schedule", "{\"month\":\"2026-11\",\"part\":\"schedule\"}"), k_export);
}

static bool receipts_total(const char *night, uint8_t reg, int hour, unsigned count, int32_t total_cents) {
    int32_t each = total_cents / (int32_t)count;
    int32_t last = total_cents - each * (int32_t)(count - 1u);
    return ltfx_receipts(ltfx_day(night), reg, hour, count - 1u, each) &&
           ltfx_receipts(ltfx_day(night), reg, hour, 1, last);
}

static bool coverage_world(void) {
    contracts_contract_t bar = ltfx_contract(BAR_B, CONTRACTS_PART_TIME, "2026-10-01", 240);
    contracts_contract_t door = ltfx_contract(DOOR_C, CONTRACTS_PART_TIME, "2026-10-01", 240);
    contracts_contract_t second = ltfx_contract(DOOR_C + 1u, CONTRACTS_PART_TIME, "2026-10-01", 240);
    if (!ltfx_open(ltfx_local("2026-11-09", 12, 0)) || ltfx_fillers(DOOR_C + 2u) != DOOR_C + 2u) return false;
    if (!ltfx_put(&bar) || !ltfx_put(&door) || !ltfx_put(&second)) return false;
    if (ltfx_rows(ltfx_ok("set_role", "{\"position\":\"Bar\",\"role\":\"bar\"}")) != 2) return false;
    if (ltfx_rows(ltfx_ok("set_role", "{\"position\":\"Door\",\"role\":\"door\"}")) != 2) return false;
    return shift(1, "2026-11-07", 22, 480, LTFX_BAR, BAR_B, true) &&
           shift(2, "2026-11-08", 1, 60, LTFX_BAR, DOOR_C + 2u, true) &&
           shift(3, "2026-11-07", 22, 480, LTFX_DOOR, DOOR_C, true) &&
           shift(4, "2026-11-07", 22, 120, LTFX_DOOR, DOOR_C + 1u, true);
}

static bool coverage_receipts(void) {
    return receipts_total("2026-11-07", SALES_REG_BAR, 11, 39, 31050) &&
           receipts_total("2026-11-07", SALES_REG_BAR, 12, 44, 40200) &&
           receipts_total("2026-11-07", SALES_REG_BAR, 13, 52, 45550) &&
           receipts_total("2026-11-07", SALES_REG_DOOR, 11, 60, 48000) &&
           receipts_total("2026-11-07", SALES_REG_DOOR, 12, 36, 28800);
}

static void t_coverage_example(ctest_t *test) {
    CHECK(test, coverage_world() && coverage_receipts());
    CHECK_EQ_STR(test, ltfx_ok("get_staff_coverage", "{\"date\":\"2026-11-07\"}"), k_coverage);
}

static bool december_shift(unsigned event, const char *night, bool night_shift, uint32_t person) {
    return night_shift ? shift(event, night, 22, 480, LTFX_BAR, person, false)
                       : shift(event, night, 20, 300, LTFX_BAR, person, false);
}

static bool december_staff(void) {
    contracts_contract_t staff[3];
    uint32_t index;
    if (!ltfx_open(ltfx_local("2026-11-27", 10, 0)) || !people_ready()) return false;
    if (ltfx_person("Bar B", "bar-b@example.test") != BAR_B) return false;
    if (ltfx_person("Door C", "door-c@example.test") != DOOR_C) return false;
    for (index = 0; index < 3; index++) {
        staff[index] = ltfx_contract(BAR_A + index, CONTRACTS_PART_TIME, "2026-10-15", 240);
        staff[index].reference_months = 1;
        staff[index].period_start_day = ltfx_day("2026-11-01");
        if (!ltfx_put(&staff[index])) return false;
    }
    ltfx_set_caller(ANA);
    return true;
}

static const char *const k_bar_a_nights[] = {"2026-12-04", "2026-12-05", "2026-12-11", "2026-12-12",
                                             "2026-12-18", "2026-12-19", "2026-12-25", "2026-12-26"};
static const char *const k_bar_b_nights[] = {"2026-12-04", "2026-12-05", "2026-12-11", "2026-12-12",
                                             "2026-12-18", "2026-12-19", "2026-12-26"};
static const char *const k_door_c_nights[] = {"2026-12-04", "2026-12-05", "2026-12-11",
                                              "2026-12-12", "2026-12-18", "2026-12-19"};

static bool nights_of(unsigned first_event, const char *const *nights, unsigned count, uint32_t person) {
    unsigned index;
    for (index = 0; index < count; index++) {
        if (!december_shift(first_event + index, nights[index], true, person)) return false;
    }
    return true;
}

static bool december_world(void) {
    return december_staff() && nights_of(10, k_bar_a_nights, 8, BAR_A) && nights_of(20, k_bar_b_nights, 7, BAR_B) &&
           nights_of(30, k_door_c_nights, 6, DOOR_C) && december_shift(40, "2026-12-03", false, BAR_A) &&
           december_shift(41, "2026-12-10", false, BAR_B) && december_shift(42, "2026-12-17", false, BAR_B) &&
           december_shift(43, "2026-12-25", false, DOOR_C) && december_shift(44, "2026-12-26", false, DOOR_C);
}

static void t_approve_example(ctest_t *test) {
    CHECK(test, december_world());
    CHECK_EQ_STR(test, ltfx_ok("approve_schedule", "{\"month\":\"2026-12\"}"),
                 "Approved the schedule of 2026-12: 26 shifts, 182:30 planned.\n");
}

static void t_approve_refusal_example(ctest_t *test) {
    CHECK(test, december_staff());
    CHECK(test, december_shift(10, "2026-12-04", true, BAR_A));
    CHECK(test, shift(11, "2026-12-05", 14, 240, LTFX_BAR, BAR_A, false));
    CHECK_EQ_STR(test, ltfx_error("approve_schedule", "{\"month\":\"2026-12\"}"),
                 "Refused: the schedule of 2026-12 breaks 1 rule; nothing approved.\n"
                 "- REST_SHORT Bar A (12) Sat 2026-12-05 (rule 2)\n");
}

CTEST_SUITE("labourtool_examples",
            {"the_owner_record_is_added", t_the_owner_record_is_added},
            {"set_contract_example", t_set_contract_example},
            {"set_role_and_list_examples", t_set_role_and_list_examples}, {"report_example", t_report_example},
            {"export_schedule_example", t_export_schedule_example}, {"coverage_example", t_coverage_example},
            {"approve_example", t_approve_example}, {"approve_refusal_example", t_approve_refusal_example})
