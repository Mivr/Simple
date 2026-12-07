#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/contracts/tests/contracts_bench.h"

static contracts_night_cover covered;

static void t_the_module_declares_its_handlers_folds_selector_and_reads(ctest_t *test) {
    const ev_module *module = &contracts_module;
    CHECK_EQ_STR(test, module->name, "staff.contracts");
    CHECK_EQ_U64(test, module->handler_count, 3);
    CHECK_EQ_U64(test, module->handlers[0].kind, STAFF_CONTRACTS_PUT);
    CHECK_EQ_U64(test, module->handlers[1].kind, STAFF_CONTRACTS_PUT_ROLE);
    CHECK_EQ_U64(test, module->handlers[2].kind, STAFF_CONTRACTS_APPROVE);
    CHECK_EQ_U64(test, module->handlers[2].emit_count, 4);
    CHECK_EQ_U64(test, module->selector_count, 1);
    CHECK_EQ_STR(test, module->selectors[0].name, "staff.contracts");
    CHECK_EQ_U64(test, module->selectors[0].bytes, sizeof(contracts_book));
    CHECK_EQ_U64(test, module->selectors[0].fold_count, 5);
    CHECK_EQ_U64(test, module->read_count, 3);
    CHECK_EQ_STR(test, module->reads[1].selector, "staff.roster");
    CHECK_EQ_STR(test, module->reads[2].selector, "venue.people");
    CHECK_EQ_U64(test, module->state_bytes, sizeof(contracts_state));
}

static void t_the_scene_opens_with_the_module_and_its_readers(ctest_t *test) {
    CHECK(test, bench_scene());
    CHECK_EQ_U64(test, contracts_bench_book()->n_contracts, 0);
    CHECK_EQ_U64(test, contracts_bench_reader().roster->position[BENCH_BAR - 1].number, BENCH_BAR);
    CHECK_EQ_U64(test, contracts_bench_reader().calendar->n_events, 0);
}

static void t_bad_arguments_are_refused_by_every_state_selector(ctest_t *test) {
    const staff_schedule_row *rows[1];
    contracts_rows_page page = {.rows = rows, .skip = 0, .cap = 1};
    CHECK(test, bench_scene());
    CHECK(test, contracts_get(NULL, 1) == NULL);
    CHECK(test, contracts_get(contracts_bench_book(), 0) == NULL);
    CHECK_EQ_U64(test, contracts_list(NULL, NULL, 0), 0);
    CHECK(test, contracts_of(contracts_bench_book(), 0, contracts_bench_day("2026-11-02")) == NULL);
    CHECK(test, !contracts_declared(NULL, BENCH_ANA, contracts_bench_day("2026-11-02")));
    CHECK_EQ_U64(test, contracts_role_of(contracts_bench_book(), 0), STAFF_ROLE_NONE);
    CHECK_EQ_U64(test, contracts_role_of(contracts_bench_book(), CONTRACTS_ROLES_CAP + 1), STAFF_ROLE_NONE);
    CHECK(test, contracts_approval_of(contracts_bench_book(), contracts_bench_day("2026-11-02")) == NULL);
    CHECK_EQ_U64(test, contracts_approved_rows(contracts_bench_book(), contracts_bench_month("2026-11"), &page), 0);
    CHECK_EQ_U64(test, contracts_approved_rows(contracts_bench_book(), contracts_bench_month("2026-11"), NULL), 0);
}

static void t_bad_arguments_are_refused_by_every_computation(ctest_t *test) {
    contracts_minutes minutes;
    contracts_print fingerprint;
    contracts_range range = {0, 0};
    contracts_world world = contracts_bench_world();
    CHECK(test, bench_scene());
    CHECK(test, !contracts_shift_minutes(0, 60, 0, NULL));
    CHECK(test, !contracts_shift_minutes(100, 100, 0, &minutes));
    CHECK_EQ_I64(test, contracts_norm_minutes(NULL, contracts_bench_day("2026-11-01"), contracts_bench_day("2026-11-30")), 0);
    CHECK(test, !contracts_period(NULL, contracts_bench_day("2026-11-02"), &range));
    CHECK(test, !contracts_fingerprint(&world, contracts_bench_day("2026-11-02"), &fingerprint));
    CHECK(test, !contracts_fingerprint(NULL, contracts_bench_month("2026-11"), &fingerprint));
    CHECK(test, !contracts_coverage(&world, NULL, contracts_bench_day("2026-11-02"), &covered));
    CHECK(test, !contracts_coverage(&world, bench_money_to_change(), 5, &covered));
}

static void t_findings_refuse_a_reversed_range_and_a_missing_world(ctest_t *test) {
    contracts_finding items[1];
    contracts_found found = {.items = items, .cap = 1, .matched = 9};
    contracts_world world = contracts_bench_world();
    contracts_range reversed = {contracts_bench_day("2026-11-30"), contracts_bench_day("2026-11-01")};
    contracts_range range = {contracts_bench_day("2026-11-01"), contracts_bench_day("2026-11-30")};
    CHECK(test, bench_scene());
    CHECK_EQ_U64(test, contracts_findings(&world, &reversed, &found), 0);
    CHECK_EQ_U64(test, found.matched, 0);
    CHECK_EQ_U64(test, contracts_findings(NULL, &range, &found), 0);
    CHECK_EQ_U64(test, contracts_findings(&world, NULL, &found), 0);
    CHECK_EQ_U64(test, contracts_findings(&world, &range, NULL), 0);
    found.items = NULL;
    CHECK_EQ_U64(test, contracts_findings(&world, &range, &found), 0);
    found.cap = 0;
    CHECK_EQ_U64(test, contracts_findings(&world, &range, &found), 0);
}

CTEST_SUITE("contracts_module",
    {"the_module_declares_its_handlers_folds_selector_and_reads",
     t_the_module_declares_its_handlers_folds_selector_and_reads},
    {"the_scene_opens_with_the_module_and_its_readers", t_the_scene_opens_with_the_module_and_its_readers},
    {"bad_arguments_are_refused_by_every_state_selector", t_bad_arguments_are_refused_by_every_state_selector},
    {"bad_arguments_are_refused_by_every_computation", t_bad_arguments_are_refused_by_every_computation},
    {"findings_refuse_a_reversed_range_and_a_missing_world", t_findings_refuse_a_reversed_range_and_a_missing_world})
