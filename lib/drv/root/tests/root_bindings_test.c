#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/root/tests/fixture.h"

static const uint16_t OUTLETS[] = {FX_SEND, FX_RECEIVED, FX_LINE, FX_REQUEST, FX_REFUSED};

static void t_an_unbound_outlet_is_a_start_finding(ctest_t *test) {
    root_fx_reset();
    CHECK(test, fx_drop_binding(FX_LINE));
    CHECK_EQ_I64(test, fx_serve(8), ROOT_EXIT_FAILED);
    CHECK_EQ_U64(test, fx_line_count(), 1);
    CHECK(test, fx_line_at(0)->error);
    CHECK_EQ_STR(test, fx_line_at(0)->text, "demo: the outlet front 4097 has no driver");
    CHECK(test, fx_data_has("events.raw"));
    CHECK_EQ_U64(test, fx_turns, 0);
    CHECK(test, !fx_lock_held);
    CHECK(test, fx_store_zero());
}

static void t_every_outlet_needs_a_driver(ctest_t *test) {
    char expected[96];
    for (uint32_t index = 0; index < sizeof OUTLETS / sizeof OUTLETS[0]; index++) {
        root_fx_reset();
        CHECK(test, fx_drop_binding(OUTLETS[index]));
        CHECK_EQ_I64(test, fx_serve(8), ROOT_EXIT_FAILED);
        CHECK(test, snprintf(expected, sizeof expected, "demo: the outlet front %u has no driver", OUTLETS[index]) > 0);
        CHECK(test, fx_said_error(expected));
        CHECK(test, !fx_said("serving"));
    }
}

static void misfit_is_refused(ctest_t *test, root_binding binding) {
    char expected[96];
    root_fx_reset();
    fx_bindings[fx_config.binding_count++] = binding;
    CHECK_EQ_I64(test, fx_serve(8), ROOT_EXIT_FAILED);
    CHECK(test, snprintf(expected, sizeof expected, "demo: the binding %u %u does not fit the application",
                         binding.system, binding.kind) > 0);
    CHECK_EQ_U64(test, fx_line_count(), 1);
    CHECK_EQ_STR(test, fx_line_at(0)->text, expected);
    CHECK_EQ_U64(test, fx_opens, 1);
    CHECK_EQ_U64(test, fx_lock_acquires, 0);
    CHECK(test, fx_store_zero());
}

static void t_a_binding_that_does_not_fit_is_refused_first(ctest_t *test) {
    misfit_is_refused(test, (root_binding){.system = FX_FRONT, .kind = FX_SEND, .driver = ROOT_DRIVER_CONSOLE});
    misfit_is_refused(test, (root_binding){.system = FX_FRONT, .kind = FX_LINE, .driver = ROOT_DRIVER_SOCKET});
    misfit_is_refused(test, (root_binding){.system = FX_FRONT, .kind = FX_LINE, .driver = ROOT_DRIVER_CLOCK});
    misfit_is_refused(test, (root_binding){.system = FX_FRONT, .kind = FX_TICK, .driver = ROOT_DRIVER_HTTPS});
    misfit_is_refused(test, (root_binding){.system = FX_FRONT, .kind = FX_LINE, .driver = 0});
    misfit_is_refused(test, (root_binding){.system = FX_FRONT, .kind = FX_LINE, .driver = ROOT_DRIVER_CLOCK + 1});
    misfit_is_refused(test, (root_binding){.system = 1, .kind = FX_LINE, .driver = ROOT_DRIVER_CONSOLE});
    misfit_is_refused(test, (root_binding){.system = FX_FRONT, .kind = EV_SCOPE_KINDS + 40, .driver = ROOT_DRIVER_CONSOLE});
    misfit_is_refused(test, (root_binding){.system = FX_FRONT, .kind = 2 * EV_SCOPE_KINDS + 1, .driver = ROOT_DRIVER_CONSOLE});
}

static void t_a_call_binding_needs_its_answer_kind(ctest_t *test) {
    misfit_is_refused(test, (root_binding){.system = FX_FRONT, .kind = FX_REQUEST, .reply = FX_LINE, .driver = ROOT_DRIVER_HTTPS});
    misfit_is_refused(test, (root_binding){.system = FX_FRONT, .kind = FX_REQUEST, .reply = 0, .driver = ROOT_DRIVER_HTTPS});
    misfit_is_refused(test, (root_binding){.system = FX_FRONT, .kind = FX_REQUEST, .reply = FX_ANSWERED + EV_SCOPE_KINDS,
                                           .driver = ROOT_DRIVER_HTTPS});
    misfit_is_refused(test, (root_binding){.system = FX_FRONT, .kind = FX_PART, .reply = FX_LINE, .driver = ROOT_DRIVER_BLOBS});
}

static void t_a_call_binding_brings_its_blob_row(ctest_t *test) {
    const root_wiring *wiring = &fx_memory.wiring;
    root_fx_reset();
    CHECK_EQ_I64(test, fx_serve(2), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, wiring->call_count, 1);
    CHECK_EQ_U64(test, wiring->calls[0].answered_kind, FX_ANSWERED);
    CHECK_EQ_U64(test, wiring->calls[0].stored_kind, FX_STORED);
    CHECK_EQ_U64(test, wiring->store_count, 1);
    CHECK(test, wiring->stores[0].stored_only);
    CHECK_EQ_U64(test, wiring->stores[0].part_kind, 0);
    CHECK_EQ_U64(test, wiring->stores[0].close_kind, 0);
    CHECK_EQ_U64(test, wiring->stores[0].stored_kind, FX_STORED);
    CHECK_EQ_U64(test, wiring->sockets.received_kind, FX_RECEIVED);
    CHECK_EQ_U64(test, wiring->sockets.refused_kind, FX_REFUSED);
    CHECK_EQ_U64(test, wiring->sockets.closed_kind, FX_CLOSED);
    CHECK_EQ_U64(test, wiring->tick_count, 1);
    CHECK_EQ_U64(test, wiring->binding_count, 5);
}

static void t_a_refused_request_outlet_binds_to_the_socket(ctest_t *test) {
    const root_wiring *wiring = &fx_memory.wiring;
    uint16_t found = 0;
    root_fx_reset();
    CHECK_EQ_I64(test, fx_serve(2), ROOT_EXIT_OK);
    for (uint16_t index = 0; index < wiring->binding_count; index++) {
        if (wiring->bindings[index].kind != FX_REFUSED) continue;
        CHECK_EQ_U64(test, wiring->bindings[index].driver, ROOT_SLOT_SOCKET);
        found++;
    }
    CHECK_EQ_U64(test, found, 1);
    CHECK_EQ_U64(test, wiring->sockets.refused_kind, FX_REFUSED);
}

static void t_store_bindings_share_the_blob_row(ctest_t *test) {
    const root_wiring *wiring = &fx_memory.wiring;
    root_fx_reset();
    fx_bindings[fx_config.binding_count++] =
        (root_binding){.system = FX_FRONT, .kind = FX_PART, .reply = FX_STORED, .driver = ROOT_DRIVER_BLOBS};
    fx_bindings[fx_config.binding_count++] =
        (root_binding){.system = FX_FRONT, .kind = FX_CLOSE, .reply = FX_STORED, .driver = ROOT_DRIVER_BLOBS};
    CHECK_EQ_I64(test, fx_serve(2), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, wiring->store_count, 1);
    CHECK(test, !wiring->stores[0].stored_only);
    CHECK_EQ_U64(test, wiring->stores[0].part_kind, FX_PART);
    CHECK_EQ_U64(test, wiring->stores[0].close_kind, FX_CLOSE);
    CHECK_EQ_U64(test, wiring->binding_count, 7);
}

CTEST_SUITE("root_bindings",
            {"an_unbound_outlet_is_a_start_finding", t_an_unbound_outlet_is_a_start_finding},
            {"every_outlet_needs_a_driver", t_every_outlet_needs_a_driver},
            {"a_binding_that_does_not_fit_is_refused_first", t_a_binding_that_does_not_fit_is_refused_first},
            {"a_call_binding_needs_its_answer_kind", t_a_call_binding_needs_its_answer_kind},
            {"a_call_binding_brings_its_blob_row", t_a_call_binding_brings_its_blob_row},
            {"a_refused_request_outlet_binds_to_the_socket", t_a_refused_request_outlet_binds_to_the_socket},
            {"store_bindings_share_the_blob_row", t_store_bindings_share_the_blob_row})
