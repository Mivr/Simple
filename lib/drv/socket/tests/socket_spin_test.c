#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/socket/src/socket_internal.h"
#include "lib/drv/socket/tests/fixture.h"

enum { QUIET_TURNS = 6, LONG_TURNS = 100, SECOND_MS = 1000, ANSWER = 300 };

static void started(ctest_t *test) {
    socket_kit_reset();
    CHECK(test, kit_start());
}

static net_conn *client_with(uint32_t len) {
    net_conn *conn = net_arrive(socket_kit_now());
    net_give_at(conn, socket_kit_now(), kit_built, len);
    return conn;
}

static void quiet_turns_sleep(ctest_t *test, uint32_t count) {
    uint32_t idle_before = net_idle_waits;
    uint64_t began = socket_kit_now();
    CHECK_EQ_U64(test, kit_turns(count), count);
    CHECK(test, net_idle_waits - idle_before <= 1u);
    CHECK(test, socket_kit_now() - began >= (uint64_t)(count - 1u) * SECOND_MS);
}

static void a_half_closed_client_does_not_spin_the_loop(ctest_t *test) {
    net_conn *conn;
    started(test);
    conn = kit_client_plan('S', 0);
    net_end(conn);
    CHECK_EQ_U64(test, kit_turns(2), 2);
    CHECK_EQ_U64(test, kit_front.received, 1);
    CHECK(test, sock_has(&kit_sock.connections[0], SOCK_PEER_DONE));
    quiet_turns_sleep(test, LONG_TURNS);
    CHECK(test, !conn->closed);
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){0, ANSWER, ANSWER}, 1));
    CHECK_EQ_U64(test, kit_turns(2), 2);
    CHECK(test, kit_answer_is(conn, 1, ANSWER));
    CHECK_EQ_U64(test, kit_front.reason_of[1], HTTP_CLOSED_SENT);
}

static void unread_bytes_while_an_input_is_held_do_not_spin_the_loop(ctest_t *test) {
    net_conn *held;
    net_conn *partial;
    net_conn *late;
    uint32_t len;
    started(test);
    len = kit_initialize();
    held = client_with(len - 10u);
    partial = client_with(len - 10u);
    CHECK_EQ_U64(test, kit_turns(1), 1);
    kit_set_free_bytes(1000);
    CHECK_EQ_I64(test, kit_turn(), DRVLOOP_LOW_SPACE);
    net_give_at(held, socket_kit_now(), kit_built + len - 10u, 10);
    CHECK_EQ_U64(test, kit_turns(1), 1);
    CHECK(test, drv_inlet_holding(&kit_sock.inlet));
    net_give_at(partial, socket_kit_now(), kit_built + len - 10u, 10);
    late = client_with(len);
    quiet_turns_sleep(test, QUIET_TURNS);
    CHECK(test, drv_inlet_holding(&kit_sock.inlet));
    CHECK_EQ_U64(test, partial->in_taken, len - 10u);
    CHECK(test, !late->accepted);
    kit_set_free_bytes(UINT64_MAX);
    CHECK_EQ_U64(test, kit_turns(5), 5);
    CHECK(test, held->closed && partial->closed && late->closed);
    CHECK_EQ_U64(test, kit_front.received, 3);
}

static void unread_bytes_while_the_https_driver_is_busy_do_not_spin_the_loop(ctest_t *test) {
    net_conn *conn;
    net_conn *late;
    uint32_t len;
    uint32_t calls;
    started(test);
    len = socket_kit_request('A', ANSWER, kit_built, KIT_REQUEST_MAX);
    conn = client_with(20);
    CHECK_EQ_U64(test, kit_turns(1), 1);
    CHECK(test, conn->accepted);
    kit_busy = true;
    net_give_at(conn, socket_kit_now(), kit_built + 20, len - 20u);
    late = client_with(len);
    calls = conn->recv_calls;
    quiet_turns_sleep(test, QUIET_TURNS);
    CHECK_EQ_U64(test, conn->recv_calls, calls);
    CHECK(test, !late->accepted);
    kit_busy = false;
    CHECK_EQ_U64(test, kit_turns(3), 3);
    CHECK(test, kit_answer_is(conn, 1, ANSWER));
    CHECK(test, kit_answer_is(late, 2, ANSWER));
}

CTEST_SUITE("socket_spin", {"a_half_closed_client_does_not_spin_the_loop", a_half_closed_client_does_not_spin_the_loop},
            {"unread_bytes_while_an_input_is_held_do_not_spin_the_loop",
             unread_bytes_while_an_input_is_held_do_not_spin_the_loop},
            {"unread_bytes_while_the_https_driver_is_busy_do_not_spin_the_loop",
             unread_bytes_while_the_https_driver_is_busy_do_not_spin_the_loop})
