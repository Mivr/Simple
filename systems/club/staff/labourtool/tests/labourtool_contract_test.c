#include "ctest/ctest.h"
#include "systems/club/staff/labourtool/tests/ltfx.h"

static const char k_add[] =
    "{\"person\":2,\"kind\":\"part_time\",\"daily_hours\":4,\"start_date\":\"2026-10-01\",\"end_date\":\"2026-10-31\"}";

static const char k_line_1[] =
    "Contract 1 | Bar A (2) | part_time | 4:00 a day | no summarised time | 2026-10-01 to 2026-10-31 | register not "
    "yet | medical none\n";

static bool world(void) {
    return ltfx_open(ltfx_local("2026-12-01", 10, 0)) && ltfx_person("Ana Petrova", "ana@example.test") == 1 &&
           ltfx_person("Bar A", "bar-a@example.test") == 2 && ltfx_person("Cai Sample", "cai@example.test") == 3;
}

static bool with_contract(void) {
    return world() && ltfx_rows(ltfx_ok("set_contract", k_add)) == 2;
}

static void t_a_change_keeps_what_is_not_given_and_clears_with_empty_text(ctest_t *test) {
    CHECK(test, with_contract());
    CHECK_EQ_STR(test, ltfx_ok("set_contract", "{\"contract\":1,\"end_date\":\"\",\"register_date\":\"2026-09-30\"}"),
                 "Changed contract 1.\nContract 1 | Bar A (2) | part_time | 4:00 a day | no summarised time | "
                 "2026-10-01 to open | register 2026-09-30 | medical none\n");
    CHECK_EQ_STR(test, ltfx_ok("set_contract", "{\"contract\":1,\"register_date\":\"\",\"daily_hours\":7.75}"),
                 "Changed contract 1.\nContract 1 | Bar A (2) | part_time | 7:45 a day | no summarised time | "
                 "2026-10-01 to open | register not yet | medical none\n");
}

static void t_the_same_contract_again_is_unchanged(ctest_t *test) {
    CHECK(test, with_contract());
    CHECK_EQ_STR(test, ltfx_row(ltfx_ok("set_contract", "{\"contract\":1,\"daily_hours\":4}"), 0), "Unchanged.");
    CHECK_EQ_STR(test, ltfx_ok("set_contract", "{\"contract\":1,\"daily_hours\":4}") + 11, k_line_1);
    CHECK_EQ_U64(test, ltfx_submits(), 3);
}

static void t_the_person_of_a_contract_cannot_change(ctest_t *test) {
    CHECK(test, with_contract());
    CHECK_EQ_STR(test, ltfx_error("set_contract", "{\"contract\":1,\"person\":3}"),
                 "Refused: the person of a contract cannot change; add a new contract. Nothing changed.\n");
    CHECK_EQ_U64(test, ltfx_submits(), 1);
    CHECK(test, ltfx_rows(ltfx_ok("set_contract", "{\"contract\":1,\"person\":\"bar-a@example.test\"}")) == 2);
}

static void t_overlapping_records_are_refused_with_the_first_shared_day(ctest_t *test) {
    CHECK(test, with_contract());
    CHECK_EQ_STR(test,
                 ltfx_error("set_contract", "{\"person\":2,\"kind\":\"owner\",\"start_date\":\"2026-10-31\"}"),
                 "Refused: Bar A (2) already has contract 1 on 2026-10-31; end it first. Nothing changed.\n");
    CHECK_EQ_STR(test,
                 ltfx_error("set_contract", "{\"person\":2,\"kind\":\"full_time\",\"daily_hours\":8,\"start_date\":"
                                            "\"2026-09-01\",\"end_date\":\"2026-10-05\"}"),
                 "Refused: Bar A (2) already has contract 1 on 2026-10-01; end it first. Nothing changed.\n");
    CHECK_EQ_U64(test, ltfx_submits(), 1);
    CHECK_EQ_STR(test, ltfx_row(ltfx_ok("set_contract", "{\"person\":2,\"kind\":\"civil\",\"start_date\":\"2026-10-15\"}"),
                                0),
                 "Added contract 2 for Bar A (2).");
    CHECK_EQ_STR(test,
                 ltfx_row(ltfx_ok("set_contract", "{\"person\":2,\"kind\":\"full_time\",\"daily_hours\":8,"
                                                  "\"start_date\":\"2026-11-01\",\"position\":\"booth\"}"),
                          1),
                 "Contract 3 | Bar A (2) | full_time | 8:00 a day | no summarised time | 2026-11-01 to open | register "
                 "not yet | medical none | position Booth");
}

static void t_a_kind_without_hours_clears_the_hours(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, ltfx_rows(ltfx_ok("set_contract", "{\"person\":2,\"kind\":\"part_time\",\"daily_hours\":4,"
                                                  "\"start_date\":\"2026-10-01\",\"reference_months\":3,"
                                                  "\"period_start\":\"2026-10\",\"break_minutes\":15}")) == 2);
    CHECK_EQ_STR(test, ltfx_row(ltfx_ok("list_contracts", "{}"), 1),
                 "Contract 1 | Bar A (2) | part_time | 4:00 a day | summarised 3 months from 2026-10 | 2026-10-01 to "
                 "open | register not yet | medical none | break 15 min");
    CHECK_EQ_STR(test, ltfx_row(ltfx_ok("set_contract", "{\"contract\":1,\"kind\":\"civil\"}"), 1),
                 "Contract 1 | Bar A (2) | civil | no daily hours | no summarised time | 2026-10-01 to open | register "
                 "not yet | medical none | break 15 min");
    CHECK_EQ_STR(test, ltfx_error("set_contract", "{\"contract\":1,\"kind\":\"part_time\"}"),
                 "daily_hours: give 1 to 7.75 for part_time, 8 for full_time, none for owner or civil.\n");
}

static void t_rejections_print_their_words(ctest_t *test) {
    static const struct {
        uint8_t reason;
        const char *text;
    } cases[] = {
        {CONTRACTS_REJECT_BAD_FIELD, "Refused: the contract is not valid (a field outside its limits); nothing "
                                     "changed.\n"},
        {CONTRACTS_REJECT_BAD_DATE, "Refused: the dates are not valid (end_date before start_date, or a day outside "
                                    "its range); nothing changed.\n"},
        {CONTRACTS_REJECT_UNKNOWN, "Refused: the person, contract or position is not known; nothing changed.\n"},
        {CONTRACTS_REJECT_FULL, "Refused: the list of contracts is full (64); nothing changed.\n"},
        {CONTRACTS_REJECT_FIXED, "Refused: the person of a contract cannot change; add a new contract. Nothing "
                                 "changed.\n"},
        {CONTRACTS_REJECT_OVERLAP, "Refused: the change is not valid (reason 4); nothing changed.\n"},
        {99, "Refused: the change is not valid (reason 99); nothing changed.\n"},
    };
    size_t index;
    CHECK(test, world());
    for (index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        ltfx_forge_rejection(CONTRACTS_PUT, cases[index].reason);
        CHECK_EQ_STR(test, ltfx_error("set_contract", k_add), cases[index].text);
    }
}

static void t_a_failed_submit_is_not_recorded(ctest_t *test) {
    CHECK(test, world());
    ltfx_fail_submit(1);
    CHECK_EQ_STR(test, ltfx_error("set_contract", k_add), "Not added: the change could not be recorded.\n");
    CHECK(test, ltfx_rows(ltfx_ok("set_contract", k_add)) == 2);
    ltfx_fail_submit(1);
    CHECK_EQ_STR(test, ltfx_error("set_contract", "{\"contract\":1,\"night_worker\":true}"),
                 "Not changed: the change could not be recorded.\n");
    CHECK_EQ_STR(test, ltfx_row(ltfx_ok("set_contract", "{\"contract\":1,\"night_worker\":true}"), 1),
                 "Contract 1 | Bar A (2) | part_time | 4:00 a day | no summarised time | 2026-10-01 to 2026-10-31 | "
                 "register not yet | medical none | night worker");
}

static void t_roles_set_clear_and_stay(ctest_t *test) {
    CHECK(test, world());
    CHECK_EQ_STR(test, ltfx_ok("set_role", "{\"position\":\"DOOR\",\"role\":\"door\"}"),
                 "Shifts of Door now count as door staff.\nPositions: bar none; door Door; others not counted.\n");
    CHECK_EQ_STR(test, ltfx_ok("set_role", "{\"position\":\"door\",\"role\":\"door\"}"),
                 "Unchanged: Door already counts as door staff.\nPositions: bar none; door Door; others not counted.\n");
    CHECK_EQ_STR(test, ltfx_ok("set_role", "{\"position\":\"booth\",\"role\":\"door\"}"),
                 "Shifts of Booth now count as door staff.\nPositions: bar none; door Door, Booth; others not "
                 "counted.\n");
    CHECK_EQ_STR(test, ltfx_ok("set_role", "{\"position\":\"Door\",\"role\":\"none\"}"),
                 "Shifts of Door no longer count as staff.\nPositions: bar none; door Booth; others not counted.\n");
    CHECK_EQ_STR(test, ltfx_ok("set_role", "{\"position\":\"Bar\",\"role\":\"none\"}"),
                 "Unchanged: Bar already counts as neither.\nPositions: bar none; door Booth; others not counted.\n");
}

static void t_role_refusals_and_failures(ctest_t *test) {
    CHECK(test, world());
    ltfx_forge_rejection(CONTRACTS_PUT_ROLE, CONTRACTS_REJECT_BAD_FIELD);
    CHECK_EQ_STR(test, ltfx_error("set_role", "{\"position\":\"Bar\",\"role\":\"bar\"}"),
                 "Refused: the role is not valid (a field outside its limits); nothing changed.\n");
    ltfx_forge_rejection(CONTRACTS_PUT_ROLE, CONTRACTS_REJECT_UNKNOWN);
    CHECK_EQ_STR(test, ltfx_error("set_role", "{\"position\":\"Bar\",\"role\":\"bar\"}"),
                 "Refused: the person, contract or position is not known; nothing changed.\n");
    ltfx_forge_rejection(0, 0);
    ltfx_fail_submit(1);
    CHECK_EQ_STR(test, ltfx_error("set_role", "{\"position\":\"Bar\",\"role\":\"bar\"}"),
                 "Not changed: the change could not be recorded.\n");
    CHECK_EQ_U64(test, ltfx_submitted(2), CONTRACTS_PUT_ROLE);
}

CTEST_SUITE("labourtool_contract",
            {"a_change_keeps_what_is_not_given_and_clears_with_empty_text",
             t_a_change_keeps_what_is_not_given_and_clears_with_empty_text},
            {"the_same_contract_again_is_unchanged", t_the_same_contract_again_is_unchanged},
            {"the_person_of_a_contract_cannot_change", t_the_person_of_a_contract_cannot_change},
            {"overlapping_records_are_refused_with_the_first_shared_day",
             t_overlapping_records_are_refused_with_the_first_shared_day},
            {"a_kind_without_hours_clears_the_hours", t_a_kind_without_hours_clears_the_hours},
            {"rejections_print_their_words", t_rejections_print_their_words},
            {"a_failed_submit_is_not_recorded", t_a_failed_submit_is_not_recorded},
            {"roles_set_clear_and_stay", t_roles_set_clear_and_stay},
            {"role_refusals_and_failures", t_role_refusals_and_failures})
