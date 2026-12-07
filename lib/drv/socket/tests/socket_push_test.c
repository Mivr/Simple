#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/socket/tests/fixture.h"

enum { BIG_BODY = 61440 };

static void started(ctest_t *test) {
    socket_kit_reset();
    CHECK(test, kit_start());
}

static net_conn *client_with(uint32_t len) {
    net_conn *conn = net_arrive(socket_kit_now());
    net_give_at(conn, socket_kit_now(), kit_built, len);
    return conn;
}

static void fill_the_inbox(ctest_t *test, uint32_t clients) {
    for (uint32_t index = 0; index < clients; index++) (void)client_with(kit_filler(BIG_BODY));
    kit_driver_turn(0, true, false);
    CHECK_EQ_U64(test, kit_queued(), 2);
    CHECK(test, drv_inlet_holding(&kit_sock.inlet));
}

static void a_full_inbox_holds_the_request_and_it_goes_in_once_later(ctest_t *test) {
    started(test);
    fill_the_inbox(test, 3);
    CHECK(test, socket_kit_run());
    CHECK_EQ_U64(test, kit_front.received, 2);
    kit_driver_turn(0, true, false);
    CHECK(test, !drv_inlet_holding(&kit_sock.inlet));
    CHECK(test, socket_kit_run());
    CHECK_EQ_U64(test, kit_front.received, 3);
    for (uint32_t counter = 1; counter <= 3; counter++) CHECK_EQ_U64(test, kit_front.received_of[counter], 1);
    CHECK_EQ_U64(test, kit_front.order[2], 3);
}

static void nothing_is_accepted_while_an_input_is_held(ctest_t *test) {
    net_conn *late;
    started(test);
    fill_the_inbox(test, 3);
    late = client_with(kit_initialize());
    for (uint32_t turn = 0; turn < 100; turn++) kit_driver_turn(0, true, false);
    CHECK(test, !late->accepted);
    CHECK(test, drv_inlet_holding(&kit_sock.inlet));
    CHECK_EQ_U64(test, kit_queued(), 2);
    CHECK_EQ_U64(test, kit_turns(4), 4);
    CHECK(test, late->accepted && late->closed);
    CHECK_EQ_U64(test, kit_front.received, 4);
    for (uint32_t counter = 1; counter <= 4; counter++) CHECK_EQ_U64(test, kit_front.received_of[counter], 1);
}

static void nothing_is_read_while_an_input_is_held(ctest_t *test) {
    net_conn *partial;
    started(test);
    partial = client_with(kit_initialize() - 10u);
    kit_driver_turn(0, true, false);
    fill_the_inbox(test, 3);
    net_give_at(partial, socket_kit_now(), kit_built + kit_initialize() - 10u, 10);
    for (uint32_t turn = 0; turn < 100; turn++) kit_driver_turn(0, true, false);
    CHECK_EQ_U64(test, partial->in_taken, kit_initialize() - 10u);
    CHECK_EQ_U64(test, kit_turns(4), 4);
    CHECK(test, partial->closed);
    CHECK_EQ_U64(test, kit_front.received, 4);
    CHECK_EQ_U64(test, kit_front.received_of[1], 1);
}

static void below_the_push_mark_nothing_new_is_accepted_and_reads_go_on(ctest_t *test) {
    net_conn *partial;
    net_conn *late;
    started(test);
    partial = client_with(kit_initialize() - 10u);
    CHECK_EQ_U64(test, kit_turns(1), 1);
    kit_set_free_bytes(1000);
    CHECK_EQ_I64(test, kit_turn(), DRVLOOP_LOW_SPACE);
    net_give_at(partial, socket_kit_now(), kit_built + kit_initialize() - 10u, 10);
    late = client_with(kit_initialize());
    CHECK_EQ_U64(test, kit_turns(10), 10);
    CHECK(test, !late->accepted);
    CHECK_EQ_U64(test, partial->in_taken, kit_initialize());
    CHECK(test, drv_inlet_holding(&kit_sock.inlet));
    CHECK_EQ_U64(test, kit_front.received, 0);
    kit_set_free_bytes(UINT64_MAX);
    CHECK_EQ_U64(test, kit_turns(5), 5);
    CHECK(test, late->accepted && late->closed && partial->closed);
    CHECK_EQ_U64(test, kit_front.received, 2);
    CHECK_EQ_U64(test, kit_front.order[0], 1);
    CHECK_EQ_U64(test, kit_front.closed, 2);
}

static void a_stopped_host_drops_the_request_and_closes_its_connection(ctest_t *test) {
    net_conn *conn;
    drv port = socket_kit_port();
    drv_turn turn = {.starts = 1, .accept = true};
    started(test);
    evhost_close(&socket_kit_host);
    conn = client_with(kit_initialize());
    port.turn(port.self, &turn);
    CHECK(test, conn->accepted && conn->closed);
    CHECK_EQ_U64(test, conn->out_len, 0);
    CHECK(test, kit_driver_zero());
    CHECK_EQ_U64(test, kit_sock.connections[0].phase, 0);
}

static void a_closed_notice_waits_while_an_input_is_held_and_goes_once(ctest_t *test) {
    net_conn *quiet;
    started(test);
    quiet = client_with(socket_kit_request('S', 0, kit_built, KIT_REQUEST_MAX));
    CHECK_EQ_U64(test, kit_turns(1), 1);
    CHECK_EQ_U64(test, kit_front.received, 1);
    fill_the_inbox(test, 3);
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){0, 50, 50}, 1));
    kit_driver_turn(0, true, false);
    CHECK(test, quiet->closed);
    CHECK_EQ_U64(test, quiet->out_len, 50);
    CHECK_EQ_U64(test, kit_front.closed, 0);
    CHECK(test, socket_kit_run());
    kit_driver_turn(0, true, false);
    CHECK(test, socket_kit_run());
    CHECK_EQ_U64(test, kit_front.closed_of[1], 1);
    CHECK_EQ_U64(test, kit_front.reason_of[1], HTTP_CLOSED_SENT);
    CHECK_EQ_U64(test, kit_front.sent_of[1], 50);
    CHECK_EQ_U64(test, kit_front.received, 4);
}

static void a_held_input_survives_a_thousand_turns(ctest_t *test) {
    started(test);
    fill_the_inbox(test, 3);
    for (uint32_t turn = 0; turn < 1000; turn++) kit_driver_turn(0, true, false);
    CHECK(test, drv_inlet_holding(&kit_sock.inlet));
    CHECK_EQ_U64(test, kit_turns(3), 3);
    CHECK_EQ_U64(test, kit_front.received, 3);
    CHECK_EQ_U64(test, kit_front.received_of[3], 1);
    CHECK(test, kit_driver_zero());
}

CTEST_SUITE("socket_push",
            {"a_full_inbox_holds_the_request_and_it_goes_in_once_later",
             a_full_inbox_holds_the_request_and_it_goes_in_once_later},
            {"nothing_is_accepted_while_an_input_is_held", nothing_is_accepted_while_an_input_is_held},
            {"nothing_is_read_while_an_input_is_held", nothing_is_read_while_an_input_is_held},
            {"below_the_push_mark_nothing_new_is_accepted_and_reads_go_on",
             below_the_push_mark_nothing_new_is_accepted_and_reads_go_on},
            {"a_stopped_host_drops_the_request_and_closes_its_connection",
             a_stopped_host_drops_the_request_and_closes_its_connection},
            {"a_closed_notice_waits_while_an_input_is_held_and_goes_once",
             a_closed_notice_waits_while_an_input_is_held_and_goes_once},
            {"a_held_input_survives_a_thousand_turns", a_held_input_survives_a_thousand_turns})
