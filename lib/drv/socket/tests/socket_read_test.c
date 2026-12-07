#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/socket/tests/fixture.h"

enum { SECOND_MS = 1000 };

static void started(ctest_t *test) {
    socket_kit_reset();
    CHECK(test, kit_start());
}

static net_conn *client_with(uint32_t len, uint32_t cut) {
    net_conn *conn = net_arrive(socket_kit_now());
    net_give_at(conn, socket_kit_now(), kit_built, cut < len ? cut : len);
    return conn;
}

static void each_byte_is_framed_after_its_read_and_the_request_pushed_once(ctest_t *test) {
    uint32_t len;
    net_conn *conn;
    started(test);
    len = socket_kit_request('A', 80, kit_built, KIT_REQUEST_MAX);
    conn = client_with(len, 0);
    for (uint32_t index = 0; index < len; index++) {
        net_give_at(conn, socket_kit_now(), kit_built + index, 1);
        CHECK_EQ_U64(test, kit_turns(1), 1);
        CHECK_EQ_U64(test, kit_front.received, index + 1u < len ? 0u : 1u);
    }
    CHECK_EQ_U64(test, kit_turns(2), 2);
    CHECK(test, kit_answer_is(conn, 1, 80));
    CHECK_EQ_U64(test, kit_front.received, 1);
    CHECK_EQ_U64(test, kit_front.closed, 1);
}

static void a_framing_refusal_is_one_refused_push_with_its_status(ctest_t *test) {
    static const char *const texts[] = {"POST /mcp HTTP/1.1\nHost: a\n\n", "POST /mcp HTTP/1.1\r\nHost: a\r\n\r\n",
                                        "POST /mcp HTTP/1.1\r\nHost: a\r\nTransfer-Encoding: gzip\r\n\r\n",
                                        "POST /mcp HTTP/2.0\r\nHost: a\r\nContent-Length: 0\r\n\r\n"};
    static const uint16_t statuses[] = {400, 411, 501, 505};
    for (uint32_t index = 0; index < 4; index++) {
        started(test);
        (void)client_with(kit_raw(texts[index]), UINT32_MAX);
        CHECK_EQ_U64(test, kit_turns(1), 1);
        CHECK_EQ_U64(test, kit_front.refused, 1);
        CHECK_EQ_U64(test, kit_front.received, 0);
        CHECK_EQ_U64(test, kit_front.status_of[1], statuses[index]);
    }
}

static void a_body_at_61440_is_received_and_one_more_byte_is_413(ctest_t *test) {
    started(test);
    (void)client_with(kit_filler(61440), UINT32_MAX);
    CHECK_EQ_U64(test, kit_turns(1), 1);
    CHECK_EQ_U64(test, kit_front.received, 1);
    (void)client_with(kit_filler(61441), UINT32_MAX);
    CHECK_EQ_U64(test, kit_turns(2), 2);
    CHECK_EQ_U64(test, kit_front.refused, 1);
    CHECK_EQ_U64(test, kit_front.status_of[2], 413);
}

static void mcp_header_values_at_3328_are_received_and_3329_are_431(ctest_t *test) {
    started(test);
    (void)client_with(kit_mcp_headers(3328), UINT32_MAX);
    CHECK_EQ_U64(test, kit_turns(1), 1);
    CHECK_EQ_U64(test, kit_front.received, 1);
    (void)client_with(kit_mcp_headers(3329), UINT32_MAX);
    CHECK_EQ_U64(test, kit_turns(2), 2);
    CHECK_EQ_U64(test, kit_front.refused, 1);
    CHECK_EQ_U64(test, kit_front.status_of[2], 431);
}

static void an_end_before_a_whole_request_is_400_without_a_drain(ctest_t *test) {
    net_conn *conn;
    started(test);
    conn = client_with(kit_initialize(), 30);
    net_end(conn);
    CHECK_EQ_U64(test, kit_turns(3), 3);
    CHECK_EQ_U64(test, kit_front.status_of[1], 400);
    CHECK(test, kit_status_is(conn, "HTTP/1.1 400 Bad Request\r\n"));
    CHECK(test, conn->closed);
    CHECK_EQ_U64(test, conn->closed_ms, conn->accepted_ms);
}

static void a_reset_before_a_whole_request_closes_and_pushes_nothing(ctest_t *test) {
    net_conn *conn;
    started(test);
    conn = client_with(kit_initialize(), 30);
    net_reset_at(conn, socket_kit_now());
    CHECK_EQ_U64(test, kit_turns(2), 2);
    CHECK(test, conn->closed);
    CHECK_EQ_U64(test, conn->out_len, 0);
    CHECK_EQ_U64(test, kit_front.received + kit_front.refused + kit_front.closed, 0);
    CHECK(test, kit_driver_zero());
}

static void a_stalled_request_closes_after_ten_seconds_and_pushes_nothing(ctest_t *test) {
    net_conn *conn;
    started(test);
    conn = client_with(kit_initialize(), 30);
    for (uint32_t turn = 0; turn < 30 && !conn->closed; turn++) (void)kit_turn();
    CHECK(test, conn->closed);
    CHECK_EQ_U64(test, conn->closed_ms - conn->accepted_ms, SOCK_REQUEST_MS);
    CHECK_EQ_U64(test, kit_front.received + kit_front.refused + kit_front.closed, 0);
    CHECK(test, kit_driver_zero());
}

static void time_away_in_other_drivers_does_not_count_against_the_request(ctest_t *test) {
    net_conn *conn;
    started(test);
    conn = client_with(kit_initialize(), 30);
    kit_driver_turn(0, true, false);
    for (uint32_t turn = 0; turn < 20; turn++) {
        socket_kit_advance(9 * SECOND_MS);
        kit_driver_turn(9 * SECOND_MS, true, false);
    }
    CHECK(test, !conn->closed);
    socket_kit_advance(9 * SECOND_MS);
    kit_driver_turn(0, true, false);
    CHECK(test, !conn->closed);
    socket_kit_advance(SECOND_MS);
    kit_driver_turn(0, true, false);
    CHECK(test, conn->closed);
}

static void an_unsynced_wall_clock_is_refused_as_503(ctest_t *test) {
    net_conn *conn;
    started(test);
    kit_wall_synced = false;
    conn = client_with(kit_initialize(), UINT32_MAX);
    CHECK_EQ_U64(test, kit_turns(3), 3);
    CHECK_EQ_U64(test, kit_front.status_of[1], 503);
    CHECK(test, kit_status_is(conn, "HTTP/1.1 503 Service Unavailable\r\n"));
    CHECK(test, conn->closed);
}

static void origin_path_and_method_refusals_are_403_404_and_405(ctest_t *test) {
    net_conn *conns[3];
    started(test);
    conns[0] = client_with(kit_post("/mcp", "Origin: https://other.example.test\r\n", "{}", 2), UINT32_MAX);
    conns[1] = client_with(kit_post("/other", "", "{}", 2), UINT32_MAX);
    conns[2] = client_with(kit_raw("GET /mcp HTTP/1.1\r\nHost: a\r\n\r\n"), UINT32_MAX);
    CHECK_EQ_U64(test, kit_turns(3), 3);
    CHECK_EQ_U64(test, kit_front.refused, 3);
    CHECK(test, kit_status_is(conns[0], "HTTP/1.1 403 Forbidden\r\n"));
    CHECK(test, kit_status_is(conns[1], "HTTP/1.1 404 Not Found\r\n"));
    CHECK(test, kit_status_is(conns[2], "HTTP/1.1 405 Method Not Allowed\r\nAllow: POST\r\n"));
    for (uint32_t index = 0; index < 3; index++) CHECK(test, conns[index]->closed);
}

static void bytes_after_a_whole_request_are_never_answered(ctest_t *test) {
    net_conn *conn;
    uint32_t len;
    started(test);
    len = socket_kit_request('A', 90, kit_built, KIT_REQUEST_MAX);
    conn = client_with(len, UINT32_MAX);
    net_give_at(conn, socket_kit_now(), kit_built, len);
    CHECK_EQ_U64(test, kit_turns(3), 3);
    CHECK_EQ_U64(test, kit_front.received, 1);
    CHECK(test, kit_answer_is(conn, 1, 90));
    CHECK(test, conn->closed);
}

CTEST_SUITE("socket_read",
            {"each_byte_is_framed_after_its_read_and_the_request_pushed_once",
             each_byte_is_framed_after_its_read_and_the_request_pushed_once},
            {"a_framing_refusal_is_one_refused_push_with_its_status", a_framing_refusal_is_one_refused_push_with_its_status},
            {"a_body_at_61440_is_received_and_one_more_byte_is_413", a_body_at_61440_is_received_and_one_more_byte_is_413},
            {"mcp_header_values_at_3328_are_received_and_3329_are_431",
             mcp_header_values_at_3328_are_received_and_3329_are_431},
            {"an_end_before_a_whole_request_is_400_without_a_drain", an_end_before_a_whole_request_is_400_without_a_drain},
            {"a_reset_before_a_whole_request_closes_and_pushes_nothing",
             a_reset_before_a_whole_request_closes_and_pushes_nothing},
            {"a_stalled_request_closes_after_ten_seconds_and_pushes_nothing",
             a_stalled_request_closes_after_ten_seconds_and_pushes_nothing},
            {"time_away_in_other_drivers_does_not_count_against_the_request",
             time_away_in_other_drivers_does_not_count_against_the_request},
            {"an_unsynced_wall_clock_is_refused_as_503", an_unsynced_wall_clock_is_refused_as_503},
            {"origin_path_and_method_refusals_are_403_404_and_405", origin_path_and_method_refusals_are_403_404_and_405},
            {"bytes_after_a_whole_request_are_never_answered", bytes_after_a_whole_request_are_never_answered})
