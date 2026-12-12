#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/labourwatch/tests/labourwatch_direct.h"

static const ev_handler *row_of(uint16_t kind) {
    for (uint16_t row = 0; row < labourwatch_module.handler_count; row++) {
        if (labourwatch_module.handlers[row].kind == kind) return &labourwatch_module.handlers[row];
    }
    return NULL;
}

static const evplan_instance *opened_instance(void) {
    evwire_report report;
    memset(&report, 0, sizeof report);
    if (labourwatch_direct_open(&report) != EVPLAN_OK || report.finding != EVWIRE_OK) return NULL;
    return direct_instance();
}

static void t_the_module_wires_into_venue_beside_its_reads(ctest_t *test) {
    evwire_report report;
    memset(&report, 0, sizeof report);
    CHECK_EQ_U64(test, labourwatch_direct_open(&report), EVPLAN_OK);
    CHECK_EQ_U64(test, report.finding, EVWIRE_OK);
    CHECK(test, direct_instance() != NULL);
}

static void t_the_raise_slots_name_fronts_notify_kinds(ctest_t *test) {
    const evplan_instance *instance = opened_instance();
    CHECK(test, instance != NULL);
    if (instance == NULL) return;
    CHECK_EQ_U64(test, instance->view.slot_count, 6);
    CHECK_EQ_U64(test, ev_view_kind(&instance->view, 0), VENUE_FOREIGN_NOTIFY_RAISE);
    CHECK_EQ_U64(test, ev_view_kind(&instance->view, 1), VENUE_FOREIGN_NOTIFY_OPENED);
    CHECK_EQ_U64(test, ev_view_kind(&instance->view, 2), VENUE_FOREIGN_NOTIFY_REJECTED);
}

static void t_the_reads_are_its_book_and_the_four_it_watches(ctest_t *test) {
    const evplan_instance *instance = opened_instance();
    CHECK(test, instance != NULL);
    if (instance == NULL) return;
    CHECK_EQ_U64(test, instance->view.read_count, 5);
    CHECK(test, ev_view_state(&instance->view, 0, sizeof(labourwatch_raises)) == direct_raises());
    CHECK(test, ev_view_state(&instance->view, 1, sizeof(contracts_book)) == direct_book());
    CHECK(test, ev_view_state(&instance->view, 2, sizeof(shifts_roster)) == direct_roster());
    CHECK(test, ev_view_state(&instance->view, 3, sizeof(venue_calendar_calendar)) == direct_calendar());
    CHECK(test, ev_view_state(&instance->view, 4, sizeof(venue_money_money)) == direct_money());
}

static void t_the_tick_raises_through_the_notify_slot_and_wakes(ctest_t *test) {
    const ev_handler *tick = row_of(STAFF_CLOCK_TICK);
    CHECK(test, tick != NULL);
    if (tick == NULL) return;
    CHECK_EQ_U64(test, tick->emit_count, 2);
    CHECK_EQ_U64(test, tick->emits[0].kind, DIRECT_RAISE_SLOT);
    CHECK_EQ_U64(test, tick->emits[0].most, 1);
    CHECK(test, tick->emits[0].entry == &notify_raise_entry);
    CHECK_EQ_U64(test, tick->emits[1].kind, STAFF_CLOCK_WAKE);
}

static void t_a_routed_refusal_answers_with_raise_refused_and_a_wake(ctest_t *test) {
    const ev_handler *refused = row_of(EV_KIND_STEP_REFUSED);
    CHECK(test, refused != NULL);
    if (refused == NULL) return;
    CHECK_EQ_U64(test, refused->emit_count, 2);
    CHECK_EQ_U64(test, refused->emits[0].kind, STAFF_RAISE_REFUSED);
    CHECK_EQ_U64(test, refused->emits[0].most, 1);
    CHECK_EQ_U64(test, refused->emits[1].kind, STAFF_CLOCK_WAKE);
}

static void t_every_other_handler_only_wakes(ctest_t *test) {
    CHECK_EQ_U64(test, labourwatch_module.handler_count, 19);
    for (uint16_t row = 0; row < labourwatch_module.handler_count; row++) {
        const ev_handler *handler = &labourwatch_module.handlers[row];
        if (handler->kind == STAFF_CLOCK_TICK || handler->kind == EV_KIND_STEP_REFUSED) continue;
        CHECK_EQ_U64(test, handler->emit_count, 1);
        CHECK_EQ_U64(test, handler->emits[0].kind, STAFF_CLOCK_WAKE);
    }
}

static void t_the_state_is_one_raise_book(ctest_t *test) {
    const ev_selector *selector = &labourwatch_module.selectors[0];
    CHECK_EQ_STR(test, labourwatch_module.name, "staff.labourwatch");
    CHECK_EQ_U64(test, labourwatch_module.state_bytes, LABOURWATCH_RAISES_BYTES);
    CHECK_EQ_U64(test, labourwatch_module.selector_count, 1);
    CHECK_EQ_STR(test, selector->name, "staff.labourwatch_raises");
    CHECK_EQ_U64(test, selector->fold_count, 7);
    CHECK_EQ_U64(test, selector->folds[0].kind, DIRECT_RAISE_SLOT);
    CHECK_EQ_U64(test, selector->folds[1].kind, DIRECT_RAISE_SLOT + 1u);
    CHECK_EQ_U64(test, selector->folds[2].kind, DIRECT_RAISE_SLOT + 2u);
    CHECK_EQ_U64(test, selector->folds[3].kind, STAFF_RAISE_REFUSED);
    CHECK_EQ_U64(test, selector->folds[4].kind, EV_KIND_STARTED);
    CHECK_EQ_U64(test, selector->folds[5].kind, STAFF_CLOCK_TICK);
    CHECK_EQ_U64(test, selector->folds[6].kind, STAFF_CLOCK_WAKE);
}

static void t_the_kit_wires_the_bench_subsystem(ctest_t *test) {
    CHECK(test, labourwatch_bench_open());
    CHECK(test, bench_raises() != NULL);
    CHECK(test, labourwatch_bench_book() != NULL);
    CHECK_EQ_U64(test, bench_raises()->n_raised, 0);
}

CTEST_SUITE("labourwatch_module",
            {"the_module_wires_into_venue_beside_its_reads", t_the_module_wires_into_venue_beside_its_reads},
            {"the_raise_slots_name_fronts_notify_kinds", t_the_raise_slots_name_fronts_notify_kinds},
            {"the_reads_are_its_book_and_the_four_it_watches", t_the_reads_are_its_book_and_the_four_it_watches},
            {"the_tick_raises_through_the_notify_slot_and_wakes", t_the_tick_raises_through_the_notify_slot_and_wakes},
            {"a_routed_refusal_answers_with_raise_refused_and_a_wake",
             t_a_routed_refusal_answers_with_raise_refused_and_a_wake},
            {"every_other_handler_only_wakes", t_every_other_handler_only_wakes},
            {"the_state_is_one_raise_book", t_the_state_is_one_raise_book},
            {"the_kit_wires_the_bench_subsystem", t_the_kit_wires_the_bench_subsystem})
