#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/tests/fixture.h"

enum { WIDE_ENTRY_MAX = EV_MAX_ENTRIES, RUNTIME_KINDS = 2, ROWS_AT_LIMIT = 1024 };

static evtest bench;
static evwire_report report;

static evtest_rc open_wide(uint16_t entries, bool extra_fold) {
    fixture_wide_shape shape = {.entries = entries, .extra_fold = extra_fold};
    evtest_config config = fixture_config("wide.idle");
    config.subsystem = fixture_wide(&shape);
    config.system_name = "fixture";
    config.foreign = NULL;
    config.shared = NULL;
    config.shared_count = 0;
    return evtest_open(&bench, &config, &report);
}

static void t_kinds_up_to_the_table_size_open(ctest_t *test) {
    evplan_counts counts;
    CHECK_EQ_I64(test, open_wide(EVTEST_MAX_KINDS - RUNTIME_KINDS, false), EVTEST_OK);
    CHECK(test, evplan_need(&bench.application, &counts));
    CHECK_EQ_U64(test, counts.kinds, EVTEST_MAX_KINDS);
    CHECK(test, evplan_kind_of(&bench.plan, 0, EV_SCOPE_KINDS + EVTEST_MAX_KINDS - RUNTIME_KINDS - 1) != NULL);
}

static void t_one_kind_past_the_table_size_is_memory(ctest_t *test) {
    CHECK_EQ_I64(test, open_wide(EVTEST_MAX_KINDS - RUNTIME_KINDS + 1, false), EVTEST_MEMORY);
    CHECK_EQ_U64(test, evtest_output_count(&bench), 0);
    CHECK_EQ_U64(test, evtest_next_seq(&bench), 0);
}

static void t_the_largest_catalog_is_memory_not_an_overflow(ctest_t *test) {
    CHECK_EQ_I64(test, open_wide(WIDE_ENTRY_MAX, false), EVTEST_MEMORY);
}

static void t_a_catalog_above_the_declaration_cap_is_a_wiring_failure(ctest_t *test) {
    CHECK_EQ_I64(test, open_wide(WIDE_ENTRY_MAX + 1, false), EVTEST_WIRING);
}

static void t_the_foreign_catalog_counts_against_the_kind_table(ctest_t *test) {
    fixture_wide_shape shape = {.entries = EVTEST_MAX_KINDS - RUNTIME_KINDS - 1, .extra_fold = false};
    evtest_config config = fixture_config("wide.idle");
    config.subsystem = fixture_wide(&shape);
    config.system_name = "fixture";
    config.shared_count = 0;
    CHECK_EQ_I64(test, evtest_open(&bench, &config, &report), EVTEST_OK);
    shape.entries++;
    config.subsystem = fixture_wide(&shape);
    CHECK_EQ_I64(test, evtest_open(&bench, &config, &report), EVTEST_MEMORY);
}

static void t_references_up_to_the_table_size_open(ctest_t *test) {
    evplan_counts counts;
    CHECK_EQ_I64(test, open_wide(FIXTURE_WIDE_ROWS, false), EVTEST_OK);
    CHECK(test, evplan_need(&bench.application, &counts));
    CHECK_EQ_U64(test, counts.refs, EVTEST_MAX_REFS);
}

static void t_one_reference_past_the_table_size_is_memory(ctest_t *test) {
    evplan_counts counts;
    CHECK_EQ_I64(test, open_wide(FIXTURE_WIDE_ROWS, true), EVTEST_MEMORY);
    CHECK(test, evplan_need(&bench.application, &counts));
    CHECK_EQ_U64(test, counts.refs, EVTEST_MAX_REFS + 1);
}

static void t_instances_up_to_the_table_size_open(ctest_t *test) {
    evtest_config config = fixture_config("crowd.m0019");
    config.subsystem = fixture_crowd(EV_MAX_INSTANCES);
    config.foreign = NULL;
    config.shared = fixture_crowd_shared();
    config.shared_count = EV_MAX_SHARED;
    CHECK_EQ_I64(test, evtest_open(&bench, &config, &report), EVTEST_OK);
    CHECK_EQ_U64(test, evplan_instance_count(&bench.plan, 0), EVTEST_MAX_INSTANCES);
    CHECK_EQ_U64(test, bench.instance, EV_MAX_INSTANCES - 1);
}

static void t_one_instance_past_the_subsystem_cap_is_a_wiring_failure(ctest_t *test) {
    evtest_config config = fixture_config("crowd.m0000");
    config.subsystem = fixture_crowd(EV_MAX_INSTANCES + 1);
    config.foreign = NULL;
    config.shared_count = 0;
    CHECK_EQ_I64(test, evtest_open(&bench, &config, &report), EVTEST_WIRING);
    CHECK_EQ_I64(test, report.finding, EVWIRE_TOO_MANY);
}

static void t_one_system_scope_instance_past_the_cap_is_a_wiring_failure(ctest_t *test) {
    evtest_config config = fixture_config("crowd.m0000");
    config.subsystem = fixture_crowd(1);
    config.foreign = NULL;
    config.shared = fixture_crowd_shared();
    config.shared_count = EV_MAX_SHARED + 1;
    CHECK_EQ_I64(test, evtest_open(&bench, &config, &report), EVTEST_WIRING);
    CHECK_EQ_I64(test, report.finding, EVWIRE_TOO_MANY);
}

static void t_a_failed_memory_open_leaves_the_bench_unusable(ctest_t *test) {
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, open_wide(EVTEST_MAX_KINDS, false), EVTEST_MEMORY);
    CHECK_EQ_I64(test, fixture_deliver_add(&bench, 1, 1), EVTEST_ARG);
}

CTEST_SUITE("capacity",
            {"kinds_up_to_the_table_size_open", t_kinds_up_to_the_table_size_open},
            {"one_kind_past_the_table_size_is_memory", t_one_kind_past_the_table_size_is_memory},
            {"the_largest_catalog_is_memory_not_an_overflow", t_the_largest_catalog_is_memory_not_an_overflow},
            {"a_catalog_above_the_declaration_cap_is_a_wiring_failure",
             t_a_catalog_above_the_declaration_cap_is_a_wiring_failure},
            {"the_foreign_catalog_counts_against_the_kind_table", t_the_foreign_catalog_counts_against_the_kind_table},
            {"references_up_to_the_table_size_open", t_references_up_to_the_table_size_open},
            {"one_reference_past_the_table_size_is_memory", t_one_reference_past_the_table_size_is_memory},
            {"instances_up_to_the_table_size_open", t_instances_up_to_the_table_size_open},
            {"one_instance_past_the_subsystem_cap_is_a_wiring_failure",
             t_one_instance_past_the_subsystem_cap_is_a_wiring_failure},
            {"one_system_scope_instance_past_the_cap_is_a_wiring_failure",
             t_one_system_scope_instance_past_the_cap_is_a_wiring_failure},
            {"a_failed_memory_open_leaves_the_bench_unusable", t_a_failed_memory_open_leaves_the_bench_unusable})
