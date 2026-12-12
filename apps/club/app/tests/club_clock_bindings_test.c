#include <stdbool.h>
#include <stdint.h>

#include "apps/club/app/club_app.h"
#include "ctest/ctest.h"
#include "lib/drv/root/tests/clockbind.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/money/books/catalog/books_catalog.h"

static root_binding kept[CLUB_BINDINGS];

static clockbind_table whole(void) {
    return (clockbind_table){.application = &club_application, .bindings = club_bindings, .count = CLUB_BINDINGS};
}

static clockbind_table without(uint16_t system, uint16_t kind) {
    uint16_t count = 0;
    for (uint16_t index = 0; index < CLUB_BINDINGS; index++) {
        const root_binding *binding = &club_bindings[index];
        bool dropped = binding->system == system && binding->kind == kind && binding->driver == ROOT_DRIVER_CLOCK;
        if (!dropped) kept[count++] = *binding;
    }
    return (clockbind_table){.application = &club_application, .bindings = kept, .count = count};
}

static void t_every_clock_subsystem_has_its_wake_bound(ctest_t *test) {
    clockbind_table table = whole();
    clockbind_gap gap = {0, 0};
    CHECK(test, !clockbind_wake_gap(&table, &gap));
}

static void t_every_ticking_system_sends_refusals_to_the_clock(ctest_t *test) {
    clockbind_table table = whole();
    clockbind_gap gap = {0, 0};
    CHECK(test, !clockbind_refusal_gap(&table, &gap));
}

static void t_a_wake_left_unbound_is_found(ctest_t *test) {
    clockbind_table table = without(CLUB_MONEY, BOOKS_CLOCK_WAKE);
    clockbind_gap gap = {0, 0};
    CHECK_EQ_U64(test, table.count, CLUB_BINDINGS - 1u);
    CHECK(test, clockbind_wake_gap(&table, &gap));
    CHECK_EQ_U64(test, gap.system, CLUB_MONEY);
    CHECK_EQ_U64(test, gap.kind, BOOKS_CLOCK_WAKE);
}

static void t_a_refusal_left_off_the_clock_is_found(ctest_t *test) {
    clockbind_table table = without(CLUB_FRONT, EV_KIND_STEP_REFUSED);
    clockbind_gap gap = {0, 0};
    CHECK_EQ_U64(test, table.count, CLUB_BINDINGS - 1u);
    CHECK(test, clockbind_refusal_gap(&table, &gap));
    CHECK_EQ_U64(test, gap.system, CLUB_FRONT);
    CHECK_EQ_U64(test, gap.kind, EV_KIND_STEP_REFUSED);
}

static void t_front_refusals_still_reach_the_socket(ctest_t *test) {
    bool socket = false;
    for (uint16_t index = 0; index < CLUB_BINDINGS; index++) {
        const root_binding *binding = &club_bindings[index];
        if (binding->system == CLUB_FRONT && binding->kind == EV_KIND_STEP_REFUSED) {
            socket = socket || binding->driver == ROOT_DRIVER_SOCKET;
        }
    }
    CHECK(test, socket);
    CHECK_EQ_U64(test, MCP_CLOCK_WAKE / EV_SCOPE_KINDS, MCP_CLOCK_TICK / EV_SCOPE_KINDS);
}

CTEST_SUITE("club_clock_bindings",
            {"every_clock_subsystem_has_its_wake_bound", t_every_clock_subsystem_has_its_wake_bound},
            {"every_ticking_system_sends_refusals_to_the_clock", t_every_ticking_system_sends_refusals_to_the_clock},
            {"a_wake_left_unbound_is_found", t_a_wake_left_unbound_is_found},
            {"a_refusal_left_off_the_clock_is_found", t_a_refusal_left_off_the_clock_is_found},
            {"front_refusals_still_reach_the_socket", t_front_refusals_still_reach_the_socket})
