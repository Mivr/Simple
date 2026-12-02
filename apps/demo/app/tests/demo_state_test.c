#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/demo/app/demo_app.h"
#include "apps/demo/app/tests/demo_bench.h"
#include "ctest/ctest.h"
#include "lib/mod/roll/roll.h"
#include "lib/rt/evplan/evplan.h"
#include "systems/demo_kiosk/desk/catalog/desk_catalog.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"

static demo_bench bench;

static bool build_strict(void) {
    evwire_report report;
    demo_bench_describe(&bench);
    return demo_bench_build(&bench, EVWIRE_STRICT, &report) == EVPLAN_OK;
}

static uint16_t selector_of(uint16_t system, const char *subsystem, const char *name) {
    char scoped[128];
    uint16_t found = evplan_selector_named(&bench.plan, system, name);
    if (found != EVPLAN_NONE) return found;
    snprintf(scoped, sizeof scoped, "%s/%s", subsystem, name);
    return evplan_selector_named(&bench.plan, system, scoped);
}

static void check_label(ctest_t *test, uint16_t system, const char *subsystem, const char *expected) {
    uint32_t bytes = 0;
    uint16_t selector = selector_of(system, subsystem, "roll.label");
    const roll_label *label = evplan_state(&bench.plan, system, selector, &bytes);
    CHECK(test, selector != EVPLAN_NONE);
    CHECK_EQ_U64(test, bytes, sizeof(roll_label));
    if (label == NULL) return;
    CHECK_EQ_U64(test, label->len, strlen(expected));
    CHECK_EQ_MEM(test, label->text, label->len, expected, strlen(expected));
}

static void check_selector_is_zero(ctest_t *test, uint16_t system, const char *subsystem, const ev_selector *declared) {
    uint32_t bytes = 0;
    const uint8_t *state = evplan_state(&bench.plan, system, selector_of(system, subsystem, declared->name), &bytes);
    CHECK_EQ_U64(test, bytes, declared->bytes);
    if (state == NULL) return;
    for (uint32_t index = 0; index < bytes; index++) CHECK_EQ_U64(test, state[index], 0);
}

static void check_module_states_are_zero(ctest_t *test, uint16_t system, const ev_subsystem *group, uint16_t number) {
    const ev_module *module = group->instances[number].module;
    for (uint16_t selector = 0; selector < module->selector_count; selector++) {
        if (strcmp(module->selectors[selector].name, "roll.label") == 0) continue;
        check_selector_is_zero(test, system, group->name, &module->selectors[selector]);
    }
}

static void check_every_other_state_is_zero(ctest_t *test, uint16_t system) {
    const ev_system *declared = demo_application.systems[system];
    for (uint16_t subsystem = 0; subsystem < declared->subsystem_count; subsystem++) {
        for (uint16_t number = 0; number < declared->subsystems[subsystem].instance_count; number++) {
            check_module_states_are_zero(test, system, &declared->subsystems[subsystem], number);
        }
    }
}

static void check_initial_content(ctest_t *test) {
    check_label(test, DEMO_KIOSK, "desk", "kiosk desk");
    check_label(test, DEMO_TALLY, "counts", "tally");
    check_every_other_state_is_zero(test, DEMO_KIOSK);
    check_every_other_state_is_zero(test, DEMO_TALLY);
}

static void t_both_roll_labels_read_their_labels_and_every_other_state_reads_zero_after_build(ctest_t *test) {
    CHECK(test, build_strict());
    check_initial_content(test);
}

static void dirty_every_state(void) {
    for (uint16_t system = 0; system < 2; system++) {
        for (uint16_t number = 0; number < evplan_instance_count(&bench.plan, system); number++) {
            evplan_instance *found = evplan_instance_at(&bench.plan, system, number);
            memset(found->state, 0xFF, found->module->state_bytes);
        }
    }
}

static void t_both_roll_labels_read_their_labels_and_every_other_state_reads_zero_after_state_reset(ctest_t *test) {
    CHECK(test, build_strict());
    dirty_every_state();
    evplan_clear_states(&bench.plan, DEMO_KIOSK);
    evplan_clear_states(&bench.plan, DEMO_TALLY);
    check_initial_content(test);
}

static void t_resetting_one_system_leaves_the_other_systems_states_alone(ctest_t *test) {
    uint32_t bytes = 0;
    const uint8_t *totals;
    CHECK(test, build_strict());
    dirty_every_state();
    evplan_clear_states(&bench.plan, DEMO_KIOSK);
    check_label(test, DEMO_KIOSK, "desk", "kiosk desk");
    totals = evplan_state(&bench.plan, DEMO_TALLY, selector_of(DEMO_TALLY, "counts", "counts.totals"), &bytes);
    CHECK(test, totals != NULL);
    if (totals != NULL) CHECK_EQ_U64(test, totals[0], 0xFF);
}

static uint32_t round_up_eight(uint32_t value) {
    return (value + 7u) / 8u * 8u;
}

static void t_step_budgets_of_the_plan_equal_the_declarations(ctest_t *test) {
    CHECK(test, build_strict());
    for (uint16_t system = 0; system < 2; system++) {
        CHECK_EQ_U64(test, evplan_step_bytes(&bench.plan, system), demo_application.systems[system]->step_bytes);
        CHECK_EQ_U64(test, evplan_step_bytes(&bench.plan, system), 1024);
    }
}

static void t_kiosk_largest_input_is_the_ask_entry_and_its_inbox_holds_the_declared_inputs(ctest_t *test) {
    const ev_system *kiosk = demo_application.systems[DEMO_KIOSK];
    uint32_t largest = EV_INBOX_ENTRY_OVERHEAD + round_up_eight(desk_ask_entry.fixed_bytes + desk_ask_entry.tail_max_bytes);
    CHECK(test, build_strict());
    CHECK_EQ_U64(test, evplan_largest_input(&bench.plan, DEMO_KIOSK), largest);
    CHECK_EQ_U64(test, kiosk->inbox_inputs, 64);
    CHECK_EQ_U64(test, kiosk->inbox_bytes, 8192);
    CHECK(test, kiosk->inbox_bytes >= largest);
    CHECK(test, (uint64_t)kiosk->inbox_inputs * largest <= kiosk->inbox_bytes);
}

static void t_tally_has_no_inputs_and_no_inbox(ctest_t *test) {
    const ev_system *tally = demo_application.systems[DEMO_TALLY];
    CHECK(test, build_strict());
    CHECK_EQ_U64(test, tally->input_count, 0);
    CHECK_EQ_U64(test, tally->inbox_bytes, 0);
    CHECK_EQ_U64(test, tally->inbox_inputs, 0);
    CHECK_EQ_U64(test, evplan_largest_input(&bench.plan, DEMO_TALLY), 0);
}

static void t_every_step_bound_with_its_refusal_fits_the_step_budget(ctest_t *test) {
    CHECK(test, build_strict());
    for (uint16_t system = 0; system < 2; system++) {
        for (uint16_t index = 0; index < demo_application.route_count; index++) {
            const ev_route *route = &demo_application.routes[index];
            uint64_t routed = evplan_step_bound(&bench.plan, route->into, route->into_kind, true);
            CHECK(test, routed + EV_STEP_REFUSAL_BYTES <= evplan_step_bytes(&bench.plan, route->into));
        }
        CHECK(test, evplan_step_bound(&bench.plan, system, EV_KIND_STARTED, false) + EV_STEP_REFUSAL_BYTES <=
                        evplan_step_bytes(&bench.plan, system));
    }
}

static void t_the_ask_step_bound_is_positive_and_fits_the_kiosk_budget(ctest_t *test) {
    uint64_t bound;
    CHECK(test, build_strict());
    bound = evplan_step_bound(&bench.plan, DEMO_KIOSK, DESK_ASK, false);
    CHECK(test, bound > 0);
    CHECK(test, bound + EV_STEP_REFUSAL_BYTES <= evplan_step_bytes(&bench.plan, DEMO_KIOSK));
}

static void t_the_add_step_bound_is_positive_and_fits_the_tally_budget(ctest_t *test) {
    uint64_t bound;
    CHECK(test, build_strict());
    bound = evplan_step_bound(&bench.plan, DEMO_TALLY, COUNTS_ADD, true);
    CHECK(test, bound > 0);
    CHECK(test, bound + EV_STEP_REFUSAL_BYTES <= evplan_step_bytes(&bench.plan, DEMO_TALLY));
}

CTEST_SUITE("demo_state",
            {"roll_labels_read_and_every_other_state_is_zero_after_build",
             t_both_roll_labels_read_their_labels_and_every_other_state_reads_zero_after_build},
            {"roll_labels_read_and_every_other_state_is_zero_after_reset",
             t_both_roll_labels_read_their_labels_and_every_other_state_reads_zero_after_state_reset},
            {"resetting_one_system_leaves_the_other_systems_states_alone",
             t_resetting_one_system_leaves_the_other_systems_states_alone},
            {"step_budgets_of_the_plan_equal_the_declarations", t_step_budgets_of_the_plan_equal_the_declarations},
            {"kiosk_largest_input_is_the_ask_and_the_inbox_holds_the_inputs",
             t_kiosk_largest_input_is_the_ask_entry_and_its_inbox_holds_the_declared_inputs},
            {"tally_has_no_inputs_and_no_inbox", t_tally_has_no_inputs_and_no_inbox},
            {"every_step_bound_with_its_refusal_fits_the_step_budget",
             t_every_step_bound_with_its_refusal_fits_the_step_budget},
            {"the_ask_step_bound_is_positive_and_fits_the_kiosk_budget",
             t_the_ask_step_bound_is_positive_and_fits_the_kiosk_budget},
            {"the_add_step_bound_is_positive_and_fits_the_tally_budget",
             t_the_add_step_bound_is_positive_and_fits_the_tally_budget})
