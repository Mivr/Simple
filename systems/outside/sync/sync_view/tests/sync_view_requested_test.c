#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/sync/sync_view/tests/sync_view_bench.h"

static const char *const idle_never =
    ": last successful pull never; last failure none; waiting changes 0; failed changes 0; idle.\n";

static char expected[2048];

static bool requested_is(uint8_t systems, const char *text) {
    sync_answered answered = view_bench_answered(SYNC_TOOL_NOW, SYNC_OUTCOME_REQUESTED, systems);
    view_bench_reply reply = {.is_error = false, .text = text};
    return sync_view_bench_reply_is(&answered, "", &reply);
}

static void add_idle(const char *name) {
    strcat(expected, name);
    strcat(expected, idle_never);
}

static void t_one_system_shows_its_own_line_only(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    view_bench_status()->adapters[OUTSIDE_STATUS_ICASH].last_ok_s = 1796500800;
    view_bench_money()->pos.changes[0].change = 1;
    view_bench_money()->pos.changes[0].state = POS_STATE_WAITING;
    CHECK_EQ_I64(test, view_bench_publish_status(), EVTEST_OK);
    CHECK_EQ_I64(test, view_bench_publish_money(), EVTEST_OK);
    CHECK(test, requested_is(SYNC_SYSTEM_POS,
                             "Requested a sync of pos; it runs in the background.\n"
                             "pos: last successful pull 2026-12-05 22:00; last failure none; waiting changes 1; failed changes 0; "
                             "idle.\n"));
}

static void t_each_system_is_requested_by_its_own_bit(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    strcpy(expected, "Requested a sync of access; it runs in the background.\n");
    add_idle("access");
    CHECK(test, requested_is(SYNC_SYSTEM_ACCESS, expected));
    strcpy(expected, "Requested a sync of website; it runs in the background.\n");
    add_idle("website");
    CHECK(test, requested_is(SYNC_SYSTEM_D1, expected));
    strcpy(expected, "Requested a sync of viva; it runs in the background.\n");
    add_idle("viva");
    CHECK(test, requested_is(SYNC_SYSTEM_VIVA, expected));
}

static void t_all_systems_in_registry_order(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    strcpy(expected, "Requested a sync of pos, access, website, viva; it runs in the background.\n");
    add_idle("pos");
    add_idle("access");
    add_idle("website");
    add_idle("viva");
    CHECK(test, requested_is(SYNC_SYSTEMS_ALL, expected));
}

static void t_two_systems_keep_the_registry_order(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    strcpy(expected, "Requested a sync of access, viva; it runs in the background.\n");
    add_idle("access");
    add_idle("viva");
    CHECK(test, requested_is(SYNC_SYSTEM_VIVA | SYNC_SYSTEM_ACCESS, expected));
}

static void t_asking_again_asks_again(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    strcpy(expected, "Requested a sync of website; it runs in the background.\n");
    add_idle("website");
    CHECK(test, requested_is(SYNC_SYSTEM_D1, expected));
    CHECK(test, requested_is(SYNC_SYSTEM_D1, expected));
}

static void t_a_running_system_is_said_to_run(ctest_t *test) {
    CHECK(test, sync_view_bench_open());
    view_bench_status()->adapters[OUTSIDE_STATUS_VIVA].call = 4;
    CHECK_EQ_I64(test, view_bench_publish_status(), EVTEST_OK);
    CHECK(test, requested_is(SYNC_SYSTEM_VIVA,
                             "Requested a sync of viva; it runs in the background.\n"
                             "viva: last successful pull never; last failure none; waiting changes 0; failed changes 0; "
                             "a call is running now.\n"));
}

CTEST_SUITE("sync_view_requested",
            {"one_system_shows_its_own_line_only", t_one_system_shows_its_own_line_only},
            {"each_system_is_requested_by_its_own_bit", t_each_system_is_requested_by_its_own_bit},
            {"all_systems_in_registry_order", t_all_systems_in_registry_order},
            {"two_systems_keep_the_registry_order", t_two_systems_keep_the_registry_order},
            {"asking_again_asks_again", t_asking_again_asks_again},
            {"a_running_system_is_said_to_run", t_a_running_system_is_said_to_run})
