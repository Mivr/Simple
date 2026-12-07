#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/socket/tests/fixture.h"

enum { PART = 400 };

static const char failed[] = "HTTP/1.1 500 Internal Server Error\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";

static net_conn *waiting_client(ctest_t *test) {
    net_conn *conn;
    socket_kit_reset();
    CHECK(test, kit_start());
    conn = kit_client_plan('S', 0);
    CHECK_EQ_U64(test, kit_turns(1), 1);
    CHECK_EQ_U64(test, kit_front.received, 1);
    return conn;
}

static void refusal_of(uint64_t cause, bool again) {
    ev_step_refused refused;
    memset(&refused, 0, sizeof refused);
    refused.at_seq = cause;
    if (again) {
        (void)socket_kit_deliver(EV_KIND_STEP_REFUSED, true, &refused, sizeof refused);
        return;
    }
    (void)kit_deliver_caused(EV_KIND_STEP_REFUSED, cause, &refused, sizeof refused);
}

static void a_delivery_marked_again_writes_nothing_whatever_its_kind(ctest_t *test) {
    net_conn *conn = waiting_client(test);
    CHECK(test, kit_send_again(kit_conn_of(1), (kit_span){0, PART, PART}, 1));
    refusal_of(kit_sock.connections[0].request_seq, true);
    CHECK(test, kit_send_again(kit_conn_of(7), (kit_span){0, PART, PART}, 1));
    CHECK_EQ_U64(test, kit_turns(3), 3);
    CHECK_EQ_U64(test, conn->out_len, 0);
    CHECK(test, !conn->closed);
    CHECK_EQ_U64(test, kit_front.closed, 0);
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){0, PART, PART}, 1));
    CHECK_EQ_U64(test, kit_turns(2), 2);
    CHECK(test, kit_answer_is(conn, 1, PART));
}

static void a_refused_front_step_gets_todays_bare_500(ctest_t *test) {
    net_conn *conn;
    socket_kit_reset();
    CHECK(test, kit_start());
    conn = kit_client_plan('R', 0);
    net_end_at(conn, socket_kit_now() + 500);
    for (uint32_t turn = 0; turn < 20 && !conn->closed; turn++) (void)kit_turn();
    CHECK(test, kit_reply_is(conn, (const unsigned char *)failed, sizeof failed - 1u));
    CHECK_EQ_U64(test, conn->closed_ms - conn->accepted_ms, 500);
    CHECK_EQ_U64(test, kit_turns(1), 1);
    CHECK_EQ_U64(test, kit_front.received, 1);
    CHECK_EQ_U64(test, kit_front.reason_of[1], HTTP_CLOSED_SENT);
    CHECK_EQ_U64(test, kit_front.sent_of[1], sizeof failed - 1u);
}

static void the_500_drains_two_seconds_like_today(ctest_t *test) {
    net_conn *conn;
    socket_kit_reset();
    CHECK(test, kit_start());
    conn = kit_client_plan('R', 0);
    for (uint32_t turn = 0; turn < 20 && !conn->closed; turn++) (void)kit_turn();
    CHECK(test, kit_reply_is(conn, (const unsigned char *)failed, sizeof failed - 1u));
    CHECK_EQ_U64(test, conn->closed_ms - conn->accepted_ms, SOCK_DRAIN_MS);
}

static void a_refusal_of_another_step_or_a_routed_one_changes_nothing(ctest_t *test) {
    net_conn *conn = waiting_client(test);
    uint64_t seq = kit_sock.connections[0].request_seq;
    CHECK(test, seq != 0);
    refusal_of(seq + 1u, false);
    refusal_of(0, false);
    CHECK(test, kit_deliver_caused(EV_KIND_STEP_REFUSED, seq, NULL, 0));
    CHECK_EQ_U64(test, kit_turns(2), 2);
    CHECK_EQ_U64(test, conn->out_len, 0);
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){0, PART, PART / 2u}, 0));
    refusal_of(seq, false);
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){PART / 2u, PART, PART / 2u}, 1));
    CHECK_EQ_U64(test, kit_turns(2), 2);
    CHECK(test, kit_answer_is(conn, 1, PART));
}

static void the_received_outlet_is_learned_once_and_again_is_not_learned(ctest_t *test) {
    http_received record;
    (void)waiting_client(test);
    memset(&record, 0, sizeof record);
    record.conn = kit_conn_of(1);
    CHECK(test, kit_sock.connections[0].request_seq != 0);
    kit_sock.connections[0].request_seq = 0;
    CHECK(test, socket_kit_deliver(KIND_RECEIVED, true, &record, sizeof record));
    CHECK_EQ_U64(test, kit_sock.connections[0].request_seq, 0);
    CHECK(test, socket_kit_deliver(KIND_RECEIVED, false, &record, sizeof record - 1u));
    CHECK_EQ_U64(test, kit_sock.connections[0].request_seq, 0);
    CHECK(test, socket_kit_deliver(KIND_RECEIVED, false, &record, sizeof record));
    CHECK(test, kit_sock.connections[0].request_seq != 0);
    record.conn = kit_conn_of(2);
    CHECK(test, socket_kit_deliver(KIND_RECEIVED, false, &record, sizeof record));
    CHECK_EQ_U64(test, kit_sock.connections[1].request_seq, 0);
}

static uint32_t bytes_written(void) {
    uint32_t total = 0;
    for (uint32_t index = 0; index < kit_net_count; index++) total += socket_kit_net[index].out_len;
    return total;
}

static void after_a_restart_the_redelivered_answer_writes_no_byte(ctest_t *test) {
    net_conn *before;
    net_conn *after;
    uint32_t written;
    socket_kit_reset();
    CHECK(test, kit_start());
    before = kit_client_plan('A', 300);
    kit_driver_turn(0, true, false);
    CHECK(test, socket_kit_run());
    CHECK_EQ_U64(test, before->out_len, 0);
    written = bytes_written();
    CHECK(test, kit_restart());
    CHECK(test, kit_outlets_again >= 2);
    CHECK_EQ_U64(test, bytes_written(), written);
    CHECK(test, before->closed && before->dead);
    after = kit_client_plan('A', 200);
    CHECK_EQ_U64(test, kit_turns(3), 3);
    CHECK_EQ_U64(test, bytes_written(), written + 200u);
    CHECK(test, kit_answer_is(after, 1, 200));
    CHECK_EQ_U64(test, kit_sock.starts, 2);
    CHECK_EQ_U64(test, kit_front.received, 2);
    CHECK_EQ_U64(test, kit_front.starts, 2);
}

CTEST_SUITE("socket_again",
            {"a_delivery_marked_again_writes_nothing_whatever_its_kind",
             a_delivery_marked_again_writes_nothing_whatever_its_kind},
            {"a_refused_front_step_gets_todays_bare_500", a_refused_front_step_gets_todays_bare_500},
            {"the_500_drains_two_seconds_like_today", the_500_drains_two_seconds_like_today},
            {"a_refusal_of_another_step_or_a_routed_one_changes_nothing",
             a_refusal_of_another_step_or_a_routed_one_changes_nothing},
            {"the_received_outlet_is_learned_once_and_again_is_not_learned",
             the_received_outlet_is_learned_once_and_again_is_not_learned},
            {"after_a_restart_the_redelivered_answer_writes_no_byte", after_a_restart_the_redelivered_answer_writes_no_byte})
