#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/socket/tests/fixture.h"

static void started(ctest_t *test) {
    socket_kit_reset();
    CHECK(test, kit_start());
}

static void while_https_is_busy_nothing_is_accepted(ctest_t *test) {
    net_conn *conns[3];
    started(test);
    kit_busy = true;
    for (uint32_t index = 0; index < 3; index++) conns[index] = kit_client_plan('A', 100u + index);
    CHECK_EQ_U64(test, kit_turns(20), 20);
    for (uint32_t index = 0; index < 3; index++) CHECK(test, !conns[index]->accepted);
    CHECK_EQ_U64(test, kit_front.received, 0);
    kit_busy = false;
    CHECK_EQ_U64(test, kit_turns(3), 3);
    for (uint32_t index = 0; index < 3; index++) {
        CHECK(test, kit_answer_is(conns[index], index + 1u, 100u + index));
        CHECK_EQ_U64(test, kit_front.order[index], index + 1u);
    }
}

static void while_https_is_busy_the_edge_is_not_called(ctest_t *test) {
    net_conn *conn;
    uint32_t len;
    uint32_t calls;
    started(test);
    len = socket_kit_request('A', 100, kit_built, KIT_REQUEST_MAX);
    conn = net_arrive(socket_kit_now());
    net_give_at(conn, socket_kit_now(), kit_built, 20);
    CHECK_EQ_U64(test, kit_turns(1), 1);
    CHECK(test, conn->accepted);
    kit_busy = true;
    net_give_at(conn, socket_kit_now(), kit_built + 20, len - 20u);
    calls = conn->recv_calls;
    CHECK_EQ_U64(test, kit_turns(5), 5);
    CHECK_EQ_U64(test, conn->recv_calls, calls);
    CHECK_EQ_U64(test, kit_sock.connections[0].read_len, 20);
    CHECK_EQ_U64(test, kit_front.received + kit_front.refused, 0);
    kit_busy = false;
    CHECK_EQ_U64(test, kit_turns(2), 2);
    CHECK(test, kit_answer_is(conn, 1, 100));
}

static void replies_still_go_out_while_https_is_busy(ctest_t *test) {
    net_conn *conn;
    started(test);
    conn = kit_client_plan('S', 0);
    CHECK_EQ_U64(test, kit_turns(1), 1);
    kit_busy = true;
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){0, 300, 300}, 1));
    CHECK_EQ_U64(test, kit_turns(1), 1);
    CHECK(test, kit_answer_is(conn, 1, 300));
    CHECK(test, conn->closed);
}

static void connections_waiting_for_https_are_served_in_arrival_order(ctest_t *test) {
    net_conn *conns[4];
    started(test);
    kit_busy = true;
    for (uint32_t index = 0; index < 4; index++) {
        conns[index] = kit_client_plan('A', 50u + index);
        CHECK_EQ_U64(test, kit_turns(1), 1);
        socket_kit_advance(10);
    }
    kit_busy = false;
    CHECK_EQ_U64(test, kit_turns(3), 3);
    for (uint32_t index = 0; index < 4; index++) {
        CHECK_EQ_U64(test, kit_front.order[index], index + 1u);
        CHECK(test, kit_answer_is(conns[index], index + 1u, 50u + index));
    }
}

CTEST_SUITE("socket_tls", {"while_https_is_busy_nothing_is_accepted", while_https_is_busy_nothing_is_accepted},
            {"while_https_is_busy_the_edge_is_not_called", while_https_is_busy_the_edge_is_not_called},
            {"replies_still_go_out_while_https_is_busy", replies_still_go_out_while_https_is_busy},
            {"connections_waiting_for_https_are_served_in_arrival_order",
             connections_waiting_for_https_are_served_in_arrival_order})
