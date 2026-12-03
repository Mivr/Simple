#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/demo/app/demo_app.h"
#include "apps/demo/app/tests/demo_bench.h"
#include "ctest/ctest.h"
#include "lib/mod/roll/catalog/roll_catalog.h"
#include "lib/mod/roll/roll.h"
#include "lib/rt/evplan/evplan.h"
#include "systems/demo_kiosk/desk/catalog/desk_catalog.h"
#include "systems/demo_kiosk/desk/desk/desk.h"
#include "systems/demo_kiosk/foreign/kiosk_foreign.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/counts/counter/counter.h"

static demo_bench bench;

static bool build_strict(void) {
    evwire_report report;
    demo_bench_describe(&bench);
    return demo_bench_build(&bench, EVWIRE_STRICT, &report) == EVPLAN_OK;
}

static const ev_system *system_of(uint16_t system) {
    return demo_application.systems[system];
}

static const ev_instance *declared_instance(uint16_t system, uint16_t number) {
    const ev_system *declared = system_of(system);
    for (uint16_t subsystem = 0; subsystem < declared->subsystem_count; subsystem++) {
        if (number < declared->subsystems[subsystem].instance_count) {
            return &declared->subsystems[subsystem].instances[number];
        }
        number = (uint16_t)(number - declared->subsystems[subsystem].instance_count);
    }
    return NULL;
}

static uint16_t declared_instances(uint16_t system) {
    uint16_t total = 0;
    for (uint16_t subsystem = 0; subsystem < system_of(system)->subsystem_count; subsystem++) {
        total = (uint16_t)(total + system_of(system)->subsystems[subsystem].instance_count);
    }
    return total;
}

static uint32_t declared_rows(uint16_t system, bool folds) {
    uint32_t total = 0;
    for (uint16_t number = 0; number < declared_instances(system); number++) {
        const ev_module *module = declared_instance(system, number)->module;
        if (!folds) total += module->handler_count;
        for (uint16_t selector = 0; folds && selector < module->selector_count; selector++) {
            total += module->selectors[selector].fold_count;
        }
    }
    return total;
}

static uint32_t declared_selectors(uint16_t system) {
    uint32_t total = 0;
    for (uint16_t number = 0; number < declared_instances(system); number++) {
        total += declared_instance(system, number)->module->selector_count;
    }
    return total;
}

static uint32_t rows_in_catalog(uint16_t system, const ev_catalog *catalog, bool folds) {
    uint32_t total = 0;
    for (uint16_t index = 0; index < catalog->entry_count; index++) {
        const evplan_kind *kind = evplan_kind_of(&bench.plan, system, (uint16_t)(catalog->scope * EV_SCOPE_KINDS + index));
        if (kind != NULL) total += folds ? kind->fold_count : kind->handler_count;
    }
    return total;
}

static uint32_t rows_in_plan(uint16_t system, bool folds) {
    const ev_system *declared = system_of(system);
    uint32_t total = rows_in_catalog(system, &ev_rt_catalog, folds);
    for (uint16_t subsystem = 0; subsystem < declared->subsystem_count; subsystem++) {
        total += rows_in_catalog(system, declared->subsystems[subsystem].catalog, folds);
    }
    if (declared->foreign != NULL) total += rows_in_catalog(system, declared->foreign, folds);
    return total;
}

static uint32_t kind_rows_of(uint16_t system, const ev_catalog *catalog) {
    uint32_t total = 0;
    if (catalog == NULL) return 0;
    for (uint16_t index = 0; index < catalog->entry_count; index++) {
        const evplan_kind *kind = evplan_kind_of(&bench.plan, system, (uint16_t)(catalog->scope * EV_SCOPE_KINDS + index));
        if (kind != NULL && kind->entry == catalog->entries[index]) total++;
    }
    return total;
}

static uint32_t declared_entries(uint16_t system) {
    const ev_system *declared = system_of(system);
    uint32_t total = ev_rt_catalog.entry_count;
    if (declared->foreign != NULL) total += declared->foreign->entry_count;
    for (uint16_t subsystem = 0; subsystem < declared->subsystem_count; subsystem++) {
        total += declared->subsystems[subsystem].catalog->entry_count;
    }
    return total;
}

static uint32_t kind_rows_in_plan(uint16_t system) {
    const ev_system *declared = system_of(system);
    uint32_t total = kind_rows_of(system, &ev_rt_catalog) + kind_rows_of(system, declared->foreign);
    for (uint16_t subsystem = 0; subsystem < declared->subsystem_count; subsystem++) {
        total += kind_rows_of(system, declared->subsystems[subsystem].catalog);
    }
    return total;
}

static void t_plan_has_a_kind_row_per_entry_of_every_catalog_of_each_system(ctest_t *test) {
    CHECK(test, build_strict());
    CHECK_EQ_U64(test, kind_rows_in_plan(DEMO_KIOSK), declared_entries(DEMO_KIOSK));
    CHECK_EQ_U64(test, kind_rows_in_plan(DEMO_TALLY), declared_entries(DEMO_TALLY));
    CHECK_EQ_U64(test, declared_entries(DEMO_KIOSK) + declared_entries(DEMO_TALLY), DEMO_PLAN_KINDS);
}

static void t_plan_holds_every_handler_row_the_modules_declare_in_each_system(ctest_t *test) {
    CHECK(test, build_strict());
    CHECK_EQ_U64(test, rows_in_plan(DEMO_KIOSK, false), declared_rows(DEMO_KIOSK, false));
    CHECK_EQ_U64(test, rows_in_plan(DEMO_TALLY, false), declared_rows(DEMO_TALLY, false));
}

static void t_plan_holds_every_fold_row_the_modules_declare_in_each_system(ctest_t *test) {
    CHECK(test, build_strict());
    CHECK_EQ_U64(test, rows_in_plan(DEMO_KIOSK, true), declared_rows(DEMO_KIOSK, true));
    CHECK_EQ_U64(test, rows_in_plan(DEMO_TALLY, true), declared_rows(DEMO_TALLY, true));
}

static void t_plan_references_are_the_rows_of_both_systems_and_the_four_routes(ctest_t *test) {
    evplan_counts counts = {0};
    uint32_t rows = demo_application.route_count;
    for (uint16_t system = 0; system < 2; system++) rows += declared_rows(system, false) + declared_rows(system, true);
    demo_bench_describe(&bench);
    CHECK(test, evplan_need(&bench.application, &counts));
    CHECK_EQ_U64(test, counts.refs, rows);
}

static void t_plan_holds_every_selector_the_modules_declare_in_each_system(ctest_t *test) {
    CHECK(test, build_strict());
    CHECK_EQ_U64(test, bench.plan.systems[DEMO_KIOSK].selector_count, declared_selectors(DEMO_KIOSK));
    CHECK_EQ_U64(test, bench.plan.systems[DEMO_TALLY].selector_count, declared_selectors(DEMO_TALLY));
}

static void t_plan_holds_the_four_instances_in_declaration_order(ctest_t *test) {
    CHECK(test, build_strict());
    for (uint16_t system = 0; system < 2; system++) {
        CHECK_EQ_U64(test, evplan_instance_count(&bench.plan, system), declared_instances(system));
        for (uint16_t number = 0; number < declared_instances(system); number++) {
            CHECK(test, evplan_instance_at(&bench.plan, system, number)->module == declared_instance(system, number)->module);
            CHECK(test, evplan_instance_at(&bench.plan, system, number)->state == declared_instance(system, number)->state);
        }
    }
    CHECK_EQ_U64(test, declared_instances(DEMO_KIOSK) + declared_instances(DEMO_TALLY), DEMO_PLAN_INSTANCES);
}

static void t_each_route_is_in_the_plan_with_its_origin_and_destination_kinds(ctest_t *test) {
    CHECK(test, build_strict());
    for (uint16_t index = 0; index < demo_application.route_count; index++) {
        const ev_route *route = &demo_application.routes[index];
        const evplan_kind *origin = evplan_kind_of(&bench.plan, route->from, route->from_kind);
        const evplan_kind *destination = evplan_kind_of(&bench.plan, route->into, route->into_kind);
        CHECK(test, origin != NULL && destination != NULL);
        if (origin == NULL || destination == NULL) continue;
        CHECK(test, origin->entry == route->entry);
        CHECK(test, destination->entry == route->entry);
        CHECK_EQ_U64(test, origin->target_count, 1);
        CHECK_EQ_U64(test, evplan_ref_at(&bench.plan, origin->targets)->route, index);
        CHECK(test, (destination->flags & EVPLAN_ROUTED_IN) != 0);
    }
}

static void t_origin_kinds_are_inputs_or_emitted_and_no_other_kind_is_routed_in(ctest_t *test) {
    CHECK(test, build_strict());
    CHECK(test, (evplan_kind_of(&bench.plan, DEMO_KIOSK, KIOSK_FOREIGN_COUNTS_ADD)->flags & EVPLAN_EMITTED) != 0);
    CHECK(test, (evplan_kind_of(&bench.plan, DEMO_TALLY, COUNTS_ADDED)->flags & EVPLAN_EMITTED) != 0);
    CHECK(test, (evplan_kind_of(&bench.plan, DEMO_TALLY, COUNTS_REFUSED)->flags & EVPLAN_EMITTED) != 0);
    CHECK(test, (evplan_kind_of(&bench.plan, DEMO_TALLY, COUNTS_ROLL_PRESENT)->flags & EVPLAN_EMITTED) != 0);
    CHECK(test, (evplan_kind_of(&bench.plan, DEMO_KIOSK, DESK_ASK)->flags & EVPLAN_ROUTED_IN) == 0);
    CHECK(test, (evplan_kind_of(&bench.plan, DEMO_TALLY, COUNTS_ADDED)->flags & EVPLAN_ROUTED_IN) == 0);
}

static void t_desk_slots_resolve_to_the_foreign_kinds_the_routes_name(ctest_t *test) {
    const evplan_instance *desk;
    CHECK(test, build_strict());
    desk = evplan_instance_at(&bench.plan, DEMO_KIOSK, 0);
    CHECK_EQ_U64(test, desk->module->slot_count, 3);
    CHECK_EQ_U64(test, desk->slots[0], demo_application.routes[0].from_kind);
    CHECK_EQ_U64(test, desk->slots[1], demo_application.routes[1].into_kind);
    CHECK_EQ_U64(test, desk->slots[2], demo_application.routes[2].into_kind);
    for (uint16_t slot = 0; slot < 3; slot++) {
        CHECK_EQ_U64(test, desk->slots[slot] / EV_SCOPE_KINDS, EV_SCOPE_FOREIGN);
        CHECK(test, evplan_kind_of(&bench.plan, DEMO_KIOSK, desk->slots[slot])->entry == desk->module->slots[slot]);
    }
}

static void t_roll_present_slots_resolve_to_each_systems_own_kind(ctest_t *test) {
    CHECK(test, build_strict());
    CHECK_EQ_U64(test, evplan_instance_at(&bench.plan, DEMO_KIOSK, 1)->slots[0], DESK_ROLL_PRESENT);
    CHECK_EQ_U64(test, evplan_instance_at(&bench.plan, DEMO_TALLY, 1)->slots[0], COUNTS_ROLL_PRESENT);
    CHECK_EQ_U64(test, demo_application.routes[3].into_kind, DESK_ROLL_PRESENT);
    CHECK_EQ_U64(test, demo_application.routes[3].from_kind, COUNTS_ROLL_PRESENT);
}

static void t_kiosk_routed_refusal_start_bound_is_168(ctest_t *test) {
    CHECK(test, build_strict());
    CHECK_EQ_U64(test, evplan_step_bound(&bench.plan, DEMO_KIOSK, EV_KIND_STEP_REFUSED, true), 168);
}

CTEST_SUITE("demo_plan",
            {"plan_has_a_kind_row_per_entry_of_every_catalog_of_each_system",
             t_plan_has_a_kind_row_per_entry_of_every_catalog_of_each_system},
            {"plan_holds_every_handler_row_the_modules_declare_in_each_system",
             t_plan_holds_every_handler_row_the_modules_declare_in_each_system},
            {"plan_holds_every_fold_row_the_modules_declare_in_each_system",
             t_plan_holds_every_fold_row_the_modules_declare_in_each_system},
            {"plan_references_are_the_rows_of_both_systems_and_the_four_routes",
             t_plan_references_are_the_rows_of_both_systems_and_the_four_routes},
            {"plan_holds_every_selector_the_modules_declare_in_each_system",
             t_plan_holds_every_selector_the_modules_declare_in_each_system},
            {"plan_holds_the_four_instances_in_declaration_order", t_plan_holds_the_four_instances_in_declaration_order},
            {"each_route_is_in_the_plan_with_its_origin_and_destination_kinds",
             t_each_route_is_in_the_plan_with_its_origin_and_destination_kinds},
            {"origin_kinds_are_emitted_and_other_kinds_are_not_routed_in",
             t_origin_kinds_are_inputs_or_emitted_and_no_other_kind_is_routed_in},
            {"desk_slots_resolve_to_the_foreign_kinds_the_routes_name",
             t_desk_slots_resolve_to_the_foreign_kinds_the_routes_name},
            {"roll_present_slots_resolve_to_each_systems_own_kind",
             t_roll_present_slots_resolve_to_each_systems_own_kind},
            {"kiosk_routed_refusal_start_bound_is_168", t_kiosk_routed_refusal_start_bound_is_168})
