#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/watch/tests/watch_direct.h"

static const ev_handler *row_of(uint16_t kind) {
    for (uint16_t row = 0; row < watch_module.handler_count; row++) {
        if (watch_module.handlers[row].kind == kind) return &watch_module.handlers[row];
    }
    return NULL;
}

static bool emits_then_wake(const ev_handler *row, uint16_t kind) {
    if (row == NULL || row->emit_count != 2 || row->emits[0].kind != kind || row->emits[0].most != 1) return false;
    return row->emits[1].kind == INVOICES_CLOCK_WAKE && row->emits[1].most == 1;
}

static const evplan_instance *opened(void) {
    evwire_report report;
    memset(&report, 0, sizeof report);
    if (watch_direct_open(&report) != EVPLAN_OK || report.finding != EVWIRE_OK) return NULL;
    return watch_direct_instance();
}

static void t_the_module_wires_into_money_beside_its_shared_books(ctest_t *test) {
    CHECK(test, opened() != NULL);
    CHECK_EQ_STR(test, watch_module.name, "invoices.watch");
}

static void t_the_raise_slots_name_fronts_notify_kinds(ctest_t *test) {
    const evplan_instance *instance = opened();
    CHECK(test, instance != NULL);
    if (instance == NULL) return;
    CHECK_EQ_U64(test, instance->view.slot_count, 3 + WATCH_BIND_COUNT);
    CHECK_EQ_U64(test, ev_view_kind(&instance->view, 0), MONEY_FOREIGN_NOTIFY_RAISE);
    CHECK_EQ_U64(test, ev_view_kind(&instance->view, 1), MONEY_FOREIGN_NOTIFY_OPENED);
    CHECK_EQ_U64(test, ev_view_kind(&instance->view, 2), MONEY_FOREIGN_NOTIFY_REJECTED);
}

static void t_the_reads_are_its_raises_and_the_three_books(ctest_t *test) {
    const evplan_instance *instance = opened();
    CHECK(test, instance != NULL);
    if (instance == NULL) return;
    CHECK_EQ_U64(test, instance->view.read_count, 4);
    CHECK(test, ev_view_state(&instance->view, 0, sizeof(watch_raises)) == &direct_watch()->raises);
    CHECK(test, ev_view_state(&instance->view, 1, sizeof(money_invoices_slice)) == watch_direct_invoices());
    CHECK(test, ev_view_state(&instance->view, 2, sizeof(money_bank_bank)) == watch_direct_bank());
    CHECK(test, ev_view_state(&instance->view, 3, sizeof(money_ledger_shared_ledger)) == watch_direct_ledger());
}

static void t_the_tick_raises_through_the_notify_slot(ctest_t *test) {
    CHECK_EQ_U64(test, watch_module.handler_count, 13);
    CHECK(test, emits_then_wake(row_of(INVOICES_CLOCK_TICK), DIRECT_RAISE));
    CHECK(test, emits_then_wake(row_of(EV_KIND_STEP_REFUSED), INVOICES_RAISE_REFUSED));
}

static void t_the_state_is_the_raise_book(ctest_t *test) {
    CHECK_EQ_U64(test, watch_module.state_bytes, WATCH_STATE_BYTES);
    CHECK_EQ_U64(test, watch_module.selector_count, 1);
    CHECK_EQ_STR(test, watch_module.selectors[0].name, "invoices.watch_raises");
    CHECK_EQ_U64(test, watch_module.selectors[0].offset, 0);
    CHECK_EQ_U64(test, watch_module.selectors[0].bytes, WATCH_RAISES_BYTES);
    CHECK_EQ_U64(test, watch_module.selectors[0].fold_count, 7);
}

static watch_raises raises;

static void t_nothing_is_raised_or_waiting_outside_the_ids(ctest_t *test) {
    memset(&raises, 0xFF, sizeof raises);
    CHECK(test, !watch_raised(&raises, 0) && !watch_raised(&raises, WATCH_INVOICES_CAP + 1u));
    CHECK(test, !watch_waiting(&raises, 0) && !watch_waiting(&raises, UINT32_MAX));
    CHECK(test, !watch_raised(NULL, 1) && !watch_waiting(NULL, 1));
    CHECK(test, watch_raised(&raises, WATCH_INVOICES_CAP));
}

CTEST_SUITE("watch_module",
            {"the_module_wires_into_money_beside_its_shared_books", t_the_module_wires_into_money_beside_its_shared_books},
            {"the_raise_slots_name_fronts_notify_kinds", t_the_raise_slots_name_fronts_notify_kinds},
            {"the_reads_are_its_raises_and_the_three_books", t_the_reads_are_its_raises_and_the_three_books},
            {"the_tick_raises_through_the_notify_slot", t_the_tick_raises_through_the_notify_slot},
            {"the_state_is_the_raise_book", t_the_state_is_the_raise_book},
            {"nothing_is_raised_or_waiting_outside_the_ids", t_nothing_is_raised_or_waiting_outside_the_ids})
