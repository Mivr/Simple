#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/root/tests/fixture.h"

static void add_drop(uint16_t kind) {
    fx_bindings[fx_config.binding_count++] = (root_binding){.system = FX_FRONT, .kind = kind, .driver = ROOT_DRIVER_DROP};
}

static void t_a_drop_binding_counts_and_drops(ctest_t *test) {
    root_fx_reset();
    fx_note_outlet(true);
    add_drop(FX_NOTE);
    fx_requests = 3;
    CHECK_EQ_I64(test, fx_serve(8), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, fx_memory.wiring.binding_count, 6);
    CHECK_EQ_U64(test, fx_memory.wiring.bindings[5].driver, ROOT_SLOT_DROP);
    CHECK_EQ_U64(test, fx_front.book.answers, 3);
    CHECK_EQ_U64(test, fx_memory.dropped, 3);
    CHECK_EQ_U64(test, fx_said_count("answered"), 3);
}

static void t_the_exit_line_counts_dropped_deliveries(ctest_t *test) {
    root_fx_reset();
    fx_note_outlet(true);
    add_drop(FX_NOTE);
    fx_requests = 3;
    CHECK_EQ_I64(test, fx_serve(8), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, fx_said_count("demo: dropped 3"), 1);
    CHECK_EQ_STR(test, fx_line_at(fx_line_count() - 1u)->text, "demo: dropped 3");
}

static void t_a_drop_binding_is_idle_without_deliveries(ctest_t *test) {
    root_fx_reset();
    fx_note_outlet(true);
    add_drop(FX_NOTE);
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, fx_memory.dropped, 0);
    CHECK(test, fx_said("serving"));
    CHECK_EQ_U64(test, fx_said_count("dropped"), 0);
}

static void misfit_is_refused(ctest_t *test, uint16_t kind) {
    char expected[96];
    root_fx_reset();
    fx_note_outlet(true);
    add_drop(kind);
    CHECK_EQ_I64(test, fx_serve(8), ROOT_EXIT_FAILED);
    CHECK(test, snprintf(expected, sizeof expected, "demo: the binding %u %u does not fit the application", FX_FRONT, kind) > 0);
    CHECK_EQ_U64(test, fx_line_count(), 1);
    CHECK_EQ_STR(test, fx_line_at(0)->text, expected);
    CHECK_EQ_U64(test, fx_lock_acquires, 0);
    CHECK(test, fx_store_zero());
}

static void t_a_drop_binding_of_a_driven_kind_does_not_fit(ctest_t *test) {
    misfit_is_refused(test, FX_LINE);
    misfit_is_refused(test, FX_REQUEST);
    misfit_is_refused(test, FX_PART);
    misfit_is_refused(test, FX_CLOSE);
    misfit_is_refused(test, FX_SEND);
    misfit_is_refused(test, FX_RECEIVED);
    misfit_is_refused(test, FX_REFUSED);
    misfit_is_refused(test, FX_CLOSED);
    misfit_is_refused(test, EV_KIND_STEP_REFUSED);
    misfit_is_refused(test, EV_SCOPE_KINDS + 40);
}

static void t_a_drop_binding_of_another_system_is_refused(ctest_t *test) {
    root_fx_reset();
    fx_note_outlet(true);
    fx_bindings[fx_config.binding_count++] = (root_binding){.system = 1, .kind = FX_NOTE, .driver = ROOT_DRIVER_DROP};
    CHECK_EQ_I64(test, fx_serve(8), ROOT_EXIT_FAILED);
    CHECK_EQ_U64(test, fx_line_count(), 1);
}

static void t_an_unbound_outlet_still_stops_the_start(ctest_t *test) {
    char expected[96];
    root_fx_reset();
    fx_note_outlet(true);
    CHECK_EQ_I64(test, fx_serve(8), ROOT_EXIT_FAILED);
    CHECK(test, snprintf(expected, sizeof expected, "demo: the outlet front %u has no driver", FX_NOTE) > 0);
    CHECK_EQ_U64(test, fx_line_count(), 1);
    CHECK_EQ_STR(test, fx_line_at(0)->text, expected);
    CHECK_EQ_U64(test, fx_turns, 0);
    CHECK(test, !fx_lock_held);
}

CTEST_SUITE("root_drop",
            {"a_drop_binding_counts_and_drops", t_a_drop_binding_counts_and_drops},
            {"the_exit_line_counts_dropped_deliveries", t_the_exit_line_counts_dropped_deliveries},
            {"a_drop_binding_is_idle_without_deliveries", t_a_drop_binding_is_idle_without_deliveries},
            {"a_drop_binding_of_a_driven_kind_does_not_fit", t_a_drop_binding_of_a_driven_kind_does_not_fit},
            {"a_drop_binding_of_another_system_is_refused", t_a_drop_binding_of_another_system_is_refused},
            {"an_unbound_outlet_still_stops_the_start", t_an_unbound_outlet_still_stops_the_start})
