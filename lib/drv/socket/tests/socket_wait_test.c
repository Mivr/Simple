#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/socket/tests/fixture.h"

enum { TURNS_MOST = 8, ANSWER_BYTES = 300 };

static void started_waiting(ctest_t *test) {
    socket_kit_reset();
    kit_closes_wait = true;
    CHECK(test, kit_start());
}

static bool served(const net_conn *client) {
    for (uint32_t turn = 0; turn < TURNS_MOST && !client->closed; turn++) (void)kit_turn();
    return client->closed;
}

static bool close_written(void) {
    for (uint32_t turn = 0; turn < TURNS_MOST && kit_front.closed == 0; turn++) (void)kit_turn();
    return kit_front.closed == 1;
}

static void t_a_close_waits_for_the_next_group(ctest_t *test) {
    net_conn *first;
    net_conn *second;
    uint64_t closed_at;
    started_waiting(test);
    first = kit_client_plan('A', ANSWER_BYTES);
    CHECK(test, served(first));
    closed_at = socket_kit_now();
    CHECK(test, kit_answer_is(first, 1, ANSWER_BYTES));
    CHECK_EQ_U64(test, kit_front.closed, 0);
    CHECK(test, socket_kit_host.waits[FRONT].held);
    second = kit_client_plan('A', ANSWER_BYTES);
    CHECK_EQ_I64(test, kit_turn(), DRVLOOP_OK);
    CHECK(test, socket_kit_now() - closed_at < EVHOST_WAIT_MS);
    CHECK_EQ_U64(test, kit_front.received_of[2], 1);
    CHECK_EQ_U64(test, kit_front.closed_of[1], 1);
    CHECK_EQ_U64(test, kit_front.reason_of[1], HTTP_CLOSED_SENT);
    CHECK_EQ_U64(test, kit_front.sent_of[1], ANSWER_BYTES);
    CHECK(test, served(second));
    CHECK(test, kit_answer_is(second, 2, ANSWER_BYTES));
}

static void t_a_waiting_close_is_written_within_a_second(ctest_t *test) {
    net_conn *client;
    uint64_t closed_at;
    started_waiting(test);
    client = kit_client_plan('A', ANSWER_BYTES);
    CHECK(test, served(client));
    closed_at = socket_kit_now();
    CHECK_EQ_U64(test, kit_front.closed, 0);
    CHECK(test, close_written());
    CHECK(test, socket_kit_now() - closed_at <= EVHOST_WAIT_MS);
    CHECK_EQ_U64(test, kit_front.closed_of[1], 1);
    CHECK(test, !socket_kit_host.waits[FRONT].held);
}

static void t_an_unsynced_wall_writes_the_close_at_once(ctest_t *test) {
    net_conn *client;
    started_waiting(test);
    kit_wall_synced = false;
    client = kit_client_plan('A', ANSWER_BYTES);
    CHECK(test, served(client));
    CHECK_EQ_U64(test, kit_front.closed, 1);
    CHECK(test, !socket_kit_host.waits[FRONT].held);
}

static bool every_slot_free(void) {
    for (uint32_t index = 0; index < SOCK_CONNECTIONS; index++) {
        if (kit_sock.connections[index].phase != 0 || kit_sock.connections[index].conn != 0) return false;
    }
    return true;
}

static void t_a_crash_before_the_close_recovers_the_connection_as_closed(ctest_t *test) {
    net_conn *client;
    net_conn *after;
    started_waiting(test);
    client = kit_client_plan('A', ANSWER_BYTES);
    CHECK(test, served(client));
    CHECK_EQ_U64(test, kit_front.closed, 0);
    CHECK(test, kit_restart());
    CHECK_EQ_U64(test, kit_starts(), 2);
    CHECK_EQ_U64(test, kit_front.received_of[1], 1);
    CHECK_EQ_U64(test, kit_front.closed, 0);
    CHECK_EQ_U64(test, kit_front.starts, 2);
    CHECK(test, !socket_kit_host.waits[FRONT].held);
    CHECK_EQ_I64(test, kit_turn(), DRVLOOP_OK);
    CHECK(test, every_slot_free());
    CHECK(test, kit_driver_zero());
    after = kit_client_plan('A', ANSWER_BYTES);
    CHECK(test, served(after));
    CHECK(test, kit_answer_is(after, 1, ANSWER_BYTES));
    CHECK(test, close_written());
    CHECK_EQ_U64(test, kit_front.closed_of[1], 1);
}

static void t_a_waiting_close_never_refuses_a_ready_request(ctest_t *test) {
    net_conn *first;
    net_conn *clients[FIXTURE_INBOX_INPUTS];
    uint64_t fsyncs;
    started_waiting(test);
    first = kit_client_plan('A', ANSWER_BYTES);
    CHECK(test, served(first));
    CHECK(test, socket_kit_host.waits[FRONT].held);
    for (uint32_t index = 0; index < FIXTURE_INBOX_INPUTS; index++) clients[index] = kit_client_plan('A', ANSWER_BYTES);
    fsyncs = simfs_fsyncs(&kit_event_fs);
    CHECK_EQ_I64(test, kit_turn(), DRVLOOP_OK);
    CHECK(test, !drv_inlet_holding(&kit_sock.inlet));
    CHECK_EQ_U64(test, simfs_fsyncs(&kit_event_fs) - fsyncs, 2);
    CHECK_EQ_U64(test, kit_front.closed_of[1], 1);
    for (uint32_t index = 0; index < FIXTURE_INBOX_INPUTS; index++) CHECK_EQ_U64(test, kit_front.received_of[index + 2u], 1);
    for (uint32_t index = 0; index < FIXTURE_INBOX_INPUTS; index++) CHECK(test, served(clients[index]));
}

CTEST_SUITE("socket_wait", {"a_close_waits_for_the_next_group", t_a_close_waits_for_the_next_group},
            {"a_waiting_close_is_written_within_a_second", t_a_waiting_close_is_written_within_a_second},
            {"an_unsynced_wall_writes_the_close_at_once", t_an_unsynced_wall_writes_the_close_at_once},
            {"a_waiting_close_never_refuses_a_ready_request", t_a_waiting_close_never_refuses_a_ready_request},
            {"a_crash_before_the_close_recovers_the_connection_as_closed",
             t_a_crash_before_the_close_recovers_the_connection_as_closed})
