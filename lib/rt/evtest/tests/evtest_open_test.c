#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/tests/fixture.h"

static evtest bench;
static evwire_report report;

static evtest_rc open_with(const evtest_config *config) {
    return evtest_open(&bench, config, &report);
}

static void t_open_makes_a_bench_with_empty_state(ctest_t *test) {
    evtest_config config = fixture_config("counts.counter");
    const counts_totals *totals;
    CHECK_EQ_I64(test, open_with(&config), EVTEST_OK);
    CHECK_EQ_I64(test, report.finding, EVWIRE_OK);
    CHECK_EQ_U64(test, evtest_output_count(&bench), 0);
    CHECK_EQ_U64(test, evtest_next_seq(&bench), 1);
    CHECK_EQ_I64(test, evtest_refusal(&bench), EV_REFUSED_NONE);
    CHECK_EQ_U64(test, bench.instance, 0);
    totals = fixture_state(&bench);
    CHECK(test, totals != NULL);
    if (totals != NULL) CHECK_EQ_U64(test, totals->changes, 0);
}

static void t_open_finds_the_module_named_in_the_config(ctest_t *test) {
    CHECK(test, evtest_fixture_open(&bench, "counts.rogue"));
    CHECK_EQ_U64(test, bench.instance, 1);
    CHECK(test, evtest_fixture_open(&bench, "fixture.clock"));
    CHECK_EQ_U64(test, bench.instance, 2);
}

static void t_open_zeroes_the_area(ctest_t *test) {
    evtest_config config = fixture_config("counts.counter");
    memset(config.area, 0xA5, config.area_bytes);
    CHECK_EQ_I64(test, open_with(&config), EVTEST_OK);
    CHECK(test, fixture_area_zero_from(&bench, 0));
}

static void t_open_copies_initial_content_and_zeroes_the_rest(ctest_t *test) {
    uint32_t bytes = 0;
    const fixture_clock_state *clock;
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    clock = evtest_state(&bench, "fixture.starts", &bytes);
    CHECK(test, clock != NULL && bytes == sizeof *clock);
    if (clock != NULL) CHECK_EQ_U64(test, clock->starts, FIXTURE_CLOCK_START);
}

static void t_open_again_starts_from_empty_state(ctest_t *test) {
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, fixture_fold_added(&bench, 1, 5), EVTEST_OK);
    CHECK_EQ_I64(test, fixture_deliver_add(&bench, 1, 1), EVTEST_OK);
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_U64(test, fixture_state(&bench)->changes, 0);
    CHECK_EQ_U64(test, evtest_output_count(&bench), 0);
    CHECK_EQ_U64(test, evtest_next_seq(&bench), 1);
    CHECK(test, fixture_area_zero_from(&bench, 0));
}

static void t_open_needs_a_bench_and_a_config(ctest_t *test) {
    evtest_config config = fixture_config("counts.counter");
    CHECK_EQ_I64(test, evtest_open(NULL, &config, &report), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_open(&bench, NULL, &report), EVTEST_ARG);
    CHECK_EQ_I64(test, report.finding, EVWIRE_OK);
}

static void t_system_name_null_is_arg(ctest_t *test) {
    evtest_config config = fixture_config("counts.counter");
    config.system_name = NULL;
    CHECK_EQ_I64(test, open_with(&config), EVTEST_ARG);
}

static void t_subsystem_and_module_null_are_arg(ctest_t *test) {
    evtest_config config = fixture_config("counts.counter");
    config.subsystem = NULL;
    CHECK_EQ_I64(test, open_with(&config), EVTEST_ARG);
    config = fixture_config(NULL);
    CHECK_EQ_I64(test, open_with(&config), EVTEST_ARG);
}

static void t_module_not_in_the_subsystem_is_arg(ctest_t *test) {
    evtest_config config = fixture_config("counts.missing");
    CHECK_EQ_I64(test, open_with(&config), EVTEST_ARG);
    config = fixture_config("counts.counte");
    CHECK_EQ_I64(test, open_with(&config), EVTEST_ARG);
    config = fixture_config("counts.counters");
    CHECK_EQ_I64(test, open_with(&config), EVTEST_ARG);
}

static void t_area_must_be_present_aligned_and_large_enough(ctest_t *test) {
    evtest_config config = fixture_config("counts.counter");
    config.area_bytes = EV_STEP_REFUSAL_BYTES - 1;
    CHECK_EQ_I64(test, open_with(&config), EVTEST_ARG);
    config.area_bytes = EV_STEP_REFUSAL_BYTES;
    CHECK_EQ_I64(test, open_with(&config), EVTEST_OK);
    config.area = config.area + 1;
    CHECK_EQ_I64(test, open_with(&config), EVTEST_ARG);
    config.area = NULL;
    CHECK_EQ_I64(test, open_with(&config), EVTEST_ARG);
}

static void t_scratch_must_be_present_aligned_and_large_enough(ctest_t *test) {
    evtest_config config = fixture_config("counts.counter");
    config.scratch_bytes = FIXTURE_ROGUE_SCRATCH - 1;
    CHECK_EQ_I64(test, open_with(&config), EVTEST_ARG);
    config.scratch_bytes = FIXTURE_ROGUE_SCRATCH;
    CHECK_EQ_I64(test, open_with(&config), EVTEST_OK);
    config.scratch = (unsigned char *)config.scratch + 1;
    CHECK_EQ_I64(test, open_with(&config), EVTEST_ARG);
    config.scratch = NULL;
    CHECK_EQ_I64(test, open_with(&config), EVTEST_ARG);
    config.scratch_bytes = 0;
    CHECK_EQ_I64(test, open_with(&config), EVTEST_ARG);
}

static void t_a_subsystem_without_scratch_needs_none(ctest_t *test) {
    evtest_config config = fixture_config("crowd.m0000");
    config.subsystem = fixture_crowd(3);
    config.foreign = NULL;
    config.shared_count = 0;
    config.scratch = NULL;
    config.scratch_bytes = 0;
    CHECK_EQ_I64(test, open_with(&config), EVTEST_OK);
}

static void t_shared_list_needs_a_pointer_for_its_count(ctest_t *test) {
    evtest_config config = fixture_config("counts.counter");
    config.shared = NULL;
    CHECK_EQ_I64(test, open_with(&config), EVTEST_ARG);
    config.shared_count = 0;
    CHECK_EQ_I64(test, open_with(&config), EVTEST_OK);
}

static void t_open_without_a_report_works(ctest_t *test) {
    evtest_config config = fixture_config("counts.counter");
    CHECK_EQ_I64(test, evtest_open(&bench, &config, NULL), EVTEST_OK);
    config.system_name = NULL;
    CHECK_EQ_I64(test, evtest_open(&bench, &config, NULL), EVTEST_ARG);
}

static void t_wiring_failure_without_a_report_pointer(ctest_t *test) {
    evtest_config config = fixture_config("counts.counter");
    config.system_name = "other";
    CHECK_EQ_I64(test, evtest_open(&bench, &config, NULL), EVTEST_WIRING);
    config = fixture_config("counts.loop");
    config.subsystem = &fixture_loop_subsystem;
    CHECK_EQ_I64(test, evtest_open(&bench, &config, NULL), EVTEST_WIRING);
}

static void t_a_failed_open_leaves_the_bench_unusable(ctest_t *test) {
    evtest_config config = fixture_config("counts.counter");
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, fixture_deliver_add(&bench, 1, 1), EVTEST_OK);
    config.system_name = NULL;
    CHECK_EQ_I64(test, open_with(&config), EVTEST_ARG);
    CHECK_EQ_I64(test, fixture_deliver_add(&bench, 1, 1), EVTEST_ARG);
    CHECK_EQ_U64(test, evtest_output_count(&bench), 0);
    CHECK_EQ_U64(test, evtest_next_seq(&bench), 0);
    CHECK(test, evtest_state(&bench, "counts.totals", NULL) == NULL);
}

static void t_system_scope_instance_named_after_system_name_opens(ctest_t *test) {
    evtest_config config = fixture_config("counts.counter");
    CHECK_EQ_I64(test, open_with(&config), EVTEST_OK);
    CHECK_EQ_I64(test, report.finding, EVWIRE_OK);
}

static void t_system_scope_instance_named_after_another_system_fails_finding_3(ctest_t *test) {
    evtest_config config = fixture_config("counts.counter");
    config.system_name = "other";
    CHECK_EQ_I64(test, open_with(&config), EVTEST_WIRING);
    CHECK_EQ_I64(test, report.finding, EVWIRE_NAME);
    CHECK_EQ_U64(test, report.subsystem, EVWIRE_NONE);
    CHECK_EQ_U64(test, evtest_output_count(&bench), 0);
}

static void t_a_bench_without_system_scope_instances_takes_any_system_name(ctest_t *test) {
    evtest_config config = fixture_config("counts.counter");
    config.system_name = "other";
    config.shared_count = 0;
    CHECK_EQ_I64(test, open_with(&config), EVTEST_OK);
}

static void t_a_wiring_finding_is_reported_through_the_report(ctest_t *test) {
    evtest_config config = fixture_config("counts.counter");
    config.system_name = "Other";
    CHECK_EQ_I64(test, open_with(&config), EVTEST_WIRING);
    CHECK_EQ_I64(test, report.finding, EVWIRE_NAME);
}

static void t_a_cascade_cycle_is_a_wiring_failure(ctest_t *test) {
    evtest_config config = fixture_config("counts.loop");
    config.subsystem = &fixture_loop_subsystem;
    CHECK_EQ_I64(test, open_with(&config), EVTEST_WIRING);
    CHECK_EQ_I64(test, report.finding, EVWIRE_CYCLE);
    CHECK_EQ_U64(test, report.kind, COUNTS_ADDED);
}

static void t_overlapping_state_objects_are_a_wiring_failure(ctest_t *test) {
    evtest_config config = fixture_config("counts.counter");
    config.shared = fixture_overlap_shared;
    CHECK_EQ_I64(test, open_with(&config), EVTEST_WIRING);
    CHECK_EQ_I64(test, report.finding, EVWIRE_OK);
    CHECK_EQ_U64(test, report.bytes, sizeof(fixture_clock_state));
}

static void t_strict_only_rules_do_not_apply_to_a_bench(ctest_t *test) {
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_U64(test, bench.plan.mode, EVWIRE_BENCH);
    CHECK_EQ_U64(test, bench.application.system_count, 1);
    CHECK_EQ_STR(test, bench.system.name, "fixture");
}

static void t_the_foreign_catalog_adds_its_kinds(ctest_t *test) {
    evtest_config config = fixture_config("counts.counter");
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK(test, evplan_kind_of(&bench.plan, 0, FIXTURE_SIGNAL) != NULL);
    config.foreign = NULL;
    CHECK_EQ_I64(test, open_with(&config), EVTEST_OK);
    CHECK(test, evplan_kind_of(&bench.plan, 0, FIXTURE_SIGNAL) == NULL);
}

CTEST_SUITE("open",
            {"open_makes_a_bench_with_empty_state", t_open_makes_a_bench_with_empty_state},
            {"open_finds_the_module_named_in_the_config", t_open_finds_the_module_named_in_the_config},
            {"open_zeroes_the_area", t_open_zeroes_the_area},
            {"open_copies_initial_content_and_zeroes_the_rest", t_open_copies_initial_content_and_zeroes_the_rest},
            {"open_again_starts_from_empty_state", t_open_again_starts_from_empty_state},
            {"open_needs_a_bench_and_a_config", t_open_needs_a_bench_and_a_config},
            {"system_name_null_is_arg", t_system_name_null_is_arg},
            {"subsystem_and_module_null_are_arg", t_subsystem_and_module_null_are_arg},
            {"module_not_in_the_subsystem_is_arg", t_module_not_in_the_subsystem_is_arg},
            {"area_must_be_present_aligned_and_large_enough", t_area_must_be_present_aligned_and_large_enough},
            {"scratch_must_be_present_aligned_and_large_enough", t_scratch_must_be_present_aligned_and_large_enough},
            {"a_subsystem_without_scratch_needs_none", t_a_subsystem_without_scratch_needs_none},
            {"shared_list_needs_a_pointer_for_its_count", t_shared_list_needs_a_pointer_for_its_count},
            {"open_without_a_report_works", t_open_without_a_report_works},
            {"wiring_failure_without_a_report_pointer",
             t_wiring_failure_without_a_report_pointer},
            {"a_failed_open_leaves_the_bench_unusable", t_a_failed_open_leaves_the_bench_unusable},
            {"system_scope_instance_named_after_system_name_opens",
             t_system_scope_instance_named_after_system_name_opens},
            {"system_scope_instance_named_after_another_system_fails_finding_3",
             t_system_scope_instance_named_after_another_system_fails_finding_3},
            {"a_bench_without_system_scope_instances_takes_any_system_name",
             t_a_bench_without_system_scope_instances_takes_any_system_name},
            {"a_wiring_finding_is_reported_through_the_report", t_a_wiring_finding_is_reported_through_the_report},
            {"a_cascade_cycle_is_a_wiring_failure", t_a_cascade_cycle_is_a_wiring_failure},
            {"overlapping_state_objects_are_a_wiring_failure", t_overlapping_state_objects_are_a_wiring_failure},
            {"strict_only_rules_do_not_apply_to_a_bench", t_strict_only_rules_do_not_apply_to_a_bench},
            {"the_foreign_catalog_adds_its_kinds", t_the_foreign_catalog_adds_its_kinds})
