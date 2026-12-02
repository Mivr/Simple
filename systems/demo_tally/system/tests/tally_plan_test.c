#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/roll/catalog/roll_catalog.h"
#include "lib/mod/roll/roll.h"
#include "lib/rt/evplan/evplan.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/counts/counter/counter.h"
#include "systems/demo_tally/system/tally_system.h"
#include "systems/demo_tally/system/tests/tally_bench.h"

static tally_bench bench;

static bool build_bench(void) {
    evwire_report report;
    tally_bench_describe(&bench);
    return tally_bench_build(&bench, EVWIRE_BENCH, &report) == EVPLAN_OK;
}

static uint32_t declared_handler_rows(void) {
    return (uint32_t)counter_module.handler_count + roll_module.handler_count;
}

static uint32_t declared_fold_rows(void) {
    const ev_module *modules[] = {&counter_module, &roll_module};
    uint32_t total = 0;
    for (uint32_t module = 0; module < 2; module++) {
        for (uint16_t selector = 0; selector < modules[module]->selector_count; selector++) {
            total += modules[module]->selectors[selector].fold_count;
        }
    }
    return total;
}

static uint32_t declared_selectors(void) {
    return (uint32_t)counter_module.selector_count + roll_module.selector_count;
}

static uint16_t catalog_kind(uint16_t index) {
    return (uint16_t)(COUNTS_SCOPE * EV_SCOPE_KINDS + index);
}

static void t_plan_needs_two_runtime_kinds_plus_every_catalog_entry(ctest_t *test) {
    evplan_counts counts = {0};
    tally_bench_describe(&bench);
    CHECK(test, evplan_need(&bench.application, &counts));
    CHECK_EQ_U64(test, counts.kinds, 2u + counts_catalog.entry_count);
    CHECK_EQ_U64(test, counts.instances, tally_system.subsystems[0].instance_count);
    CHECK_EQ_U64(test, counts.refs, declared_handler_rows() + declared_fold_rows());
}

static void t_plan_has_one_kind_row_per_catalog_entry(ctest_t *test) {
    CHECK(test, build_bench());
    for (uint16_t index = 0; index < counts_catalog.entry_count; index++) {
        const evplan_kind *kind = evplan_kind_of(&bench.plan, TALLY_BENCH_SYSTEM, catalog_kind(index));
        CHECK(test, kind != NULL);
        if (kind != NULL) CHECK(test, kind->entry == counts_catalog.entries[index]);
    }
    CHECK(test, evplan_kind_of(&bench.plan, TALLY_BENCH_SYSTEM, catalog_kind(counts_catalog.entry_count)) == NULL);
}

static void t_plan_holds_every_handler_row_the_modules_declare(ctest_t *test) {
    uint32_t rows = 0;
    CHECK(test, build_bench());
    for (uint16_t kind = EV_KIND_STEP_REFUSED; kind <= EV_KIND_STARTED; kind++) {
        rows += evplan_kind_of(&bench.plan, TALLY_BENCH_SYSTEM, kind)->handler_count;
    }
    for (uint16_t index = 0; index < counts_catalog.entry_count; index++) {
        rows += evplan_kind_of(&bench.plan, TALLY_BENCH_SYSTEM, catalog_kind(index))->handler_count;
    }
    CHECK_EQ_U64(test, rows, declared_handler_rows());
}

static void t_plan_holds_every_fold_row_the_modules_declare(ctest_t *test) {
    uint32_t rows = 0;
    CHECK(test, build_bench());
    for (uint16_t kind = EV_KIND_STEP_REFUSED; kind <= EV_KIND_STARTED; kind++) {
        rows += evplan_kind_of(&bench.plan, TALLY_BENCH_SYSTEM, kind)->fold_count;
    }
    for (uint16_t index = 0; index < counts_catalog.entry_count; index++) {
        rows += evplan_kind_of(&bench.plan, TALLY_BENCH_SYSTEM, catalog_kind(index))->fold_count;
    }
    CHECK_EQ_U64(test, rows, declared_fold_rows());
}

static void t_plan_holds_every_selector_the_modules_declare(ctest_t *test) {
    const ev_module *modules[] = {&counter_module, &roll_module};
    CHECK(test, build_bench());
    CHECK_EQ_U64(test, bench.plan.systems[TALLY_BENCH_SYSTEM].selector_count, declared_selectors());
    for (uint32_t module = 0; module < 2; module++) {
        for (uint16_t selector = 0; selector < modules[module]->selector_count; selector++) {
            const char *name = modules[module]->selectors[selector].name;
            CHECK(test, evplan_selector_named(&bench.plan, TALLY_BENCH_SYSTEM, name) != EVPLAN_NONE);
        }
    }
}

static void t_plan_holds_both_instances_in_declaration_order(ctest_t *test) {
    CHECK(test, build_bench());
    CHECK_EQ_U64(test, evplan_instance_count(&bench.plan, TALLY_BENCH_SYSTEM), 2);
    CHECK(test, evplan_instance_at(&bench.plan, TALLY_BENCH_SYSTEM, 0)->module == &counter_module);
    CHECK(test, evplan_instance_at(&bench.plan, TALLY_BENCH_SYSTEM, 1)->module == &roll_module);
}

static void t_roll_present_slot_is_relocated_to_counts_roll_present(ctest_t *test) {
    const evplan_instance *roll;
    CHECK(test, build_bench());
    roll = evplan_instance_at(&bench.plan, TALLY_BENCH_SYSTEM, 1);
    CHECK_EQ_U64(test, roll_module.slot_count, 1);
    CHECK_EQ_U64(test, roll->slots[0], COUNTS_ROLL_PRESENT);
    CHECK(test, evplan_kind_of(&bench.plan, TALLY_BENCH_SYSTEM, roll->slots[0])->entry == &roll_present_entry);
}

static const void *selected(uint16_t selector, uint32_t expected_bytes, ctest_t *test) {
    uint32_t bytes = 0;
    const void *state = evplan_state(&bench.plan, TALLY_BENCH_SYSTEM, selector, &bytes);
    CHECK_EQ_U64(test, bytes, expected_bytes);
    return state;
}

static void check_label_and_totals_after(ctest_t *test) {
    uint16_t label = evplan_selector_named(&bench.plan, TALLY_BENCH_SYSTEM, "roll.label");
    uint16_t totals = evplan_selector_named(&bench.plan, TALLY_BENCH_SYSTEM, "counts.totals");
    const roll_label *text = selected(label, sizeof(roll_label), test);
    const counter_totals *counted = selected(totals, sizeof(counter_totals), test);
    CHECK(test, text != NULL && counted != NULL);
    if (text == NULL || counted == NULL) return;
    CHECK_EQ_U64(test, text->len, 5);
    CHECK_EQ_MEM(test, text->text, text->len, "tally", 5);
    CHECK_EQ_U64(test, counted->changes, 0);
    for (uint32_t counter = 0; counter < COUNTS_COUNTERS; counter++) CHECK_EQ_I64(test, counted->total[counter], 0);
}

static void t_label_reads_tally_and_totals_read_zero_after_build(ctest_t *test) {
    CHECK(test, build_bench());
    check_label_and_totals_after(test);
}

static void dirty_every_state(void) {
    for (uint16_t number = 0; number < evplan_instance_count(&bench.plan, TALLY_BENCH_SYSTEM); number++) {
        evplan_instance *found = evplan_instance_at(&bench.plan, TALLY_BENCH_SYSTEM, number);
        memset(found->state, 0xFF, found->module->state_bytes);
    }
}

static void t_label_reads_tally_and_totals_read_zero_after_state_reset(ctest_t *test) {
    CHECK(test, build_bench());
    dirty_every_state();
    evplan_clear_states(&bench.plan, TALLY_BENCH_SYSTEM);
    check_label_and_totals_after(test);
}

CTEST_SUITE("tally_plan",
            {"plan_needs_two_runtime_kinds_plus_every_catalog_entry",
             t_plan_needs_two_runtime_kinds_plus_every_catalog_entry},
            {"plan_has_one_kind_row_per_catalog_entry", t_plan_has_one_kind_row_per_catalog_entry},
            {"plan_holds_every_handler_row_the_modules_declare", t_plan_holds_every_handler_row_the_modules_declare},
            {"plan_holds_every_fold_row_the_modules_declare", t_plan_holds_every_fold_row_the_modules_declare},
            {"plan_holds_every_selector_the_modules_declare", t_plan_holds_every_selector_the_modules_declare},
            {"plan_holds_both_instances_in_declaration_order", t_plan_holds_both_instances_in_declaration_order},
            {"roll_present_slot_is_relocated_to_counts_roll_present",
             t_roll_present_slot_is_relocated_to_counts_roll_present},
            {"label_reads_tally_and_totals_read_zero_after_build",
             t_label_reads_tally_and_totals_read_zero_after_build},
            {"label_reads_tally_and_totals_read_zero_after_state_reset",
             t_label_reads_tally_and_totals_read_zero_after_state_reset})
