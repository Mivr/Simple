#include <stdbool.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/ask_labour/tests/ask_labour_bench.h"

static const char k_add[] =
    "{\"person\":2,\"kind\":\"part_time\",\"daily_hours\":4,\"start_date\":\"2026-10-01\",\"end_date\":\"2026-10-31\"}";

static staff_contract first_contract(void) {
    staff_contract held = bench_contract_of(BENCH_BAR_A, STAFF_KIND_PART_TIME, "2026-10-01", BENCH_PART_DAILY);
    held.contract = 1;
    held.end_day = bench_day("2026-10-31");
    return held;
}

static bool with_contract(void) {
    staff_contract held = first_contract();
    return bench_world("2026-12-01", 10) && bench_contract(&held);
}

static void t_an_addition_carries_the_merged_contract(ctest_t *test) {
    staff_contract wanted = first_contract();
    CHECK(test, bench_world("2026-12-01", 10));
    wanted.contract = 0;
    CHECK(test, bench_put_is(k_add, &wanted));
}

static void t_a_change_keeps_what_is_not_given_and_clears_with_empty_text(ctest_t *test) {
    staff_contract wanted = first_contract();
    CHECK(test, with_contract());
    wanted.end_day = 0;
    wanted.register_day = bench_day("2026-09-30");
    CHECK(test, bench_put_is("{\"contract\":1,\"end_date\":\"\",\"register_date\":\"2026-09-30\"}", &wanted));
    CHECK(test, bench_contract(&wanted));
    wanted.register_day = 0;
    wanted.daily_minutes = 465;
    CHECK(test, bench_put_is("{\"contract\":1,\"register_date\":\"\",\"daily_hours\":7.75}", &wanted));
}

static void t_the_same_contract_again_is_unchanged(ctest_t *test) {
    staff_contract wanted = first_contract();
    CHECK(test, with_contract());
    CHECK(test, bench_put_is("{\"contract\":1,\"daily_hours\":4}", &wanted));
}

static void t_the_person_of_a_contract_cannot_change(ctest_t *test) {
    staff_contract wanted = first_contract();
    CHECK(test, with_contract());
    CHECK(test, bench_refused(STAFF_TOOL_SET_CONTRACT, "{\"contract\":1,\"person\":3}",
                              "Refused: the person of a contract cannot change; add a new contract. Nothing changed."));
    CHECK(test, bench_put_is("{\"contract\":1,\"person\":\"bar-a@example.test\"}", &wanted));
    CHECK(test, bench_put_is("{\"contract\":1,\"person\":\"BAR-A@EXAMPLE.TEST\"}", &wanted));
}

static void t_overlapping_records_are_refused_with_the_first_shared_day(ctest_t *test) {
    staff_contract civil = bench_contract_of(BENCH_BAR_A, STAFF_KIND_CIVIL, "2026-10-15", 0);
    staff_contract full = bench_contract_of(BENCH_BAR_A, STAFF_KIND_FULL_TIME, "2026-11-01", 480);
    CHECK(test, with_contract());
    CHECK(test, bench_refused(STAFF_TOOL_SET_CONTRACT, "{\"person\":2,\"kind\":\"owner\",\"start_date\":\"2026-10-31\"}",
                              "Refused: Bar A (2) already has contract 1 on 2026-10-31; end it first. Nothing changed."));
    CHECK(test, bench_refused(STAFF_TOOL_SET_CONTRACT,
                              "{\"person\":2,\"kind\":\"full_time\",\"daily_hours\":8,\"start_date\":\"2026-09-01\","
                              "\"end_date\":\"2026-10-05\"}",
                              "Refused: Bar A (2) already has contract 1 on 2026-10-01; end it first. Nothing changed."));
    CHECK(test, bench_put_is("{\"person\":2,\"kind\":\"civil\",\"start_date\":\"2026-10-15\"}", &civil));
    CHECK(test, bench_contract(&civil));
    full.position = BENCH_BOOTH;
    CHECK(test, bench_put_is("{\"person\":2,\"kind\":\"full_time\",\"daily_hours\":8,\"start_date\":\"2026-11-01\","
                             "\"position\":\"booth\"}",
                             &full));
}

static void t_an_overlap_with_a_person_without_a_name_names_the_number(ctest_t *test) {
    staff_contract held = bench_contract_of(BENCH_DEE, STAFF_KIND_OWNER, "2026-10-01", 0);
    CHECK(test, bench_world("2026-12-01", 10) && bench_person(BENCH_DEE, "", "dee@example.test"));
    CHECK(test, bench_contract(&held));
    CHECK(test, bench_refused(STAFF_TOOL_SET_CONTRACT, "{\"person\":4,\"kind\":\"owner\",\"start_date\":\"2026-11-01\"}",
                              "Refused: person 4 (4) already has contract 1 on 2026-11-01; end it first. Nothing changed."));
}

static void t_a_kind_without_hours_clears_the_hours(ctest_t *test) {
    staff_contract wanted = bench_contract_of(BENCH_BAR_A, STAFF_KIND_PART_TIME, "2026-10-01", BENCH_PART_DAILY);
    CHECK(test, bench_world("2026-12-01", 10));
    wanted.reference_months = 3;
    wanted.period_start_day = bench_day("2026-10-01");
    wanted.break_minutes = 15;
    CHECK(test, bench_put_is("{\"person\":2,\"kind\":\"part_time\",\"daily_hours\":4,\"start_date\":\"2026-10-01\","
                             "\"reference_months\":3,\"period_start\":\"2026-10\",\"break_minutes\":15}",
                             &wanted));
    CHECK(test, bench_contract(&wanted));
    wanted.contract = 1;
    wanted.kind = STAFF_KIND_CIVIL;
    wanted.daily_minutes = 0;
    wanted.reference_months = 0;
    wanted.period_start_day = 0;
    CHECK(test, bench_put_is("{\"contract\":1,\"kind\":\"civil\"}", &wanted));
    CHECK(test, bench_contract(&wanted));
    CHECK(test, bench_refused(STAFF_TOOL_SET_CONTRACT, "{\"contract\":1,\"kind\":\"part_time\"}",
                              "daily_hours: give 1 to 7.75 for part_time, 8 for full_time, none for owner or civil."));
}

static void t_set_contract_example(ctest_t *test) {
    staff_contract wanted = bench_contract_of(BENCH_BAR_A, STAFF_KIND_PART_TIME, "2026-10-15", BENCH_PART_DAILY);
    CHECK(test, bench_world("2026-10-20", 12));
    wanted.reference_months = 1;
    wanted.period_start_day = bench_day("2026-11-01");
    wanted.break_minutes = 30;
    wanted.register_day = bench_day("2026-10-14");
    wanted.medical_day = bench_day("2026-10-10");
    wanted.flags = CONTRACTS_NIGHT_WORKER;
    CHECK(test, bench_put_is("{\"person\":2,\"kind\":\"part_time\",\"daily_hours\":4,\"start_date\":\"2026-10-15\","
                             "\"reference_months\":1,\"period_start\":\"2026-11\",\"break_minutes\":30,\"register_date\":"
                             "\"2026-10-14\",\"medical_date\":\"2026-10-10\",\"night_worker\":true}",
                             &wanted));
}

static void t_the_owner_record_is_added(ctest_t *test) {
    staff_contract wanted = bench_contract_of(BENCH_ANA, STAFF_KIND_OWNER, "2025-03-01", 0);
    CHECK(test, bench_world("2026-10-20", 12));
    CHECK(test, bench_put_is("{\"person\":1,\"kind\":\"owner\",\"start_date\":\"2025-03-01\"}", &wanted));
}

static void t_roles_set_clear_and_stay(ctest_t *test) {
    CHECK(test, bench_world("2026-12-01", 10));
    CHECK(test, bench_role_is("{\"position\":\"DOOR\",\"role\":\"door\"}", BENCH_DOOR, STAFF_ROLE_DOOR));
    CHECK(test, bench_role_is("{\"position\":\"door\",\"role\":\"door\"}", BENCH_DOOR, STAFF_ROLE_DOOR));
    CHECK(test, bench_role_is("{\"position\":\"booth\",\"role\":\"door\"}", BENCH_BOOTH, STAFF_ROLE_DOOR));
    CHECK(test, bench_role_is("{\"position\":\"Door\",\"role\":\"none\"}", BENCH_DOOR, STAFF_ROLE_NONE));
    CHECK(test, bench_role_is("{\"position\":\"Bar\",\"role\":\"none\"}", BENCH_BAR, STAFF_ROLE_NONE));
    CHECK(test, bench_role_is("{\"position\":\"bar\",\"role\":\"bar\"}", BENCH_BAR, STAFF_ROLE_BAR));
}

CTEST_SUITE("ask_labour_contract", {"an_addition_carries_the_merged_contract", t_an_addition_carries_the_merged_contract},
            {"a_change_keeps_what_is_not_given_and_clears_with_empty_text",
             t_a_change_keeps_what_is_not_given_and_clears_with_empty_text},
            {"the_same_contract_again_is_unchanged", t_the_same_contract_again_is_unchanged},
            {"the_person_of_a_contract_cannot_change", t_the_person_of_a_contract_cannot_change},
            {"overlapping_records_are_refused_with_the_first_shared_day",
             t_overlapping_records_are_refused_with_the_first_shared_day},
            {"an_overlap_with_a_person_without_a_name_names_the_number",
             t_an_overlap_with_a_person_without_a_name_names_the_number},
            {"a_kind_without_hours_clears_the_hours", t_a_kind_without_hours_clears_the_hours},
            {"set_contract_example", t_set_contract_example}, {"the_owner_record_is_added", t_the_owner_record_is_added},
            {"roles_set_clear_and_stay", t_roles_set_clear_and_stay})
