#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/socket/tests/fixture.h"

enum { TOTAL = 3000, PART = 1000 };

static net_conn *waiting_client(ctest_t *test) {
    net_conn *conn;
    socket_kit_reset();
    CHECK(test, kit_start());
    conn = kit_client_plan('S', 0);
    CHECK_EQ_U64(test, kit_turns(1), 1);
    CHECK_EQ_U64(test, kit_front.received, 1);
    return conn;
}

static void parts_in_order_are_one_answer_and_one_closed(ctest_t *test) {
    net_conn *conn = waiting_client(test);
    for (uint32_t offset = 0; offset < TOTAL; offset += PART) {
        CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){offset, TOTAL, PART}, offset + PART == TOTAL ? 1u : 0u));
    }
    CHECK_EQ_U64(test, kit_turns(2), 2);
    CHECK(test, kit_answer_is(conn, 1, TOTAL));
    CHECK(test, conn->closed);
    CHECK_EQ_U64(test, kit_front.closed_of[1], 1);
    CHECK_EQ_U64(test, kit_front.sent_of[1], TOTAL);
    CHECK_EQ_U64(test, kit_front.reason_of[1], HTTP_CLOSED_SENT);
}

static void a_part_out_of_order_or_repeated_is_ignored(ctest_t *test) {
    net_conn *conn = waiting_client(test);
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){PART, TOTAL, PART}, 0));
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){0, TOTAL, PART}, 0));
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){0, TOTAL, PART}, 0));
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){2 * PART, TOTAL, PART}, 1));
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){PART, TOTAL, PART}, 0));
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){2 * PART, TOTAL, PART}, 1));
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){2 * PART, TOTAL, PART}, 1));
    CHECK_EQ_U64(test, kit_turns(2), 2);
    CHECK(test, kit_answer_is(conn, 1, TOTAL));
    CHECK_EQ_U64(test, kit_front.closed_of[1], 1);
}

static void a_part_past_its_total_or_a_short_last_is_ignored(ctest_t *test) {
    net_conn *conn = waiting_client(test);
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){0, PART, PART + 1u}, 0));
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){0, TOTAL, PART}, 1));
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){UINT32_MAX - 10u, 0, PART}, 0));
    CHECK_EQ_U64(test, kit_turns(1), 1);
    CHECK_EQ_U64(test, conn->out_len, 0);
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){0, 0, PART}, 1));
    CHECK_EQ_U64(test, kit_turns(2), 2);
    CHECK_EQ_U64(test, conn->out_len, PART);
    CHECK(test, conn->closed);
}

static void send_raw(uint64_t conn, uint32_t bytes, uint32_t len, const unsigned char *patch) {
    static _Alignas(8) unsigned char record[HTTP_SEND_BYTES + 64];
    http_send part = {.conn = conn, .offset = 0, .total = 0, .bytes = bytes, .last = 1};
    memset(record, 'q', sizeof record);
    memcpy(record, &part, sizeof part);
    if (patch != NULL) memcpy(record + 20, patch, 4);
    (void)socket_kit_deliver(KIND_SEND, false, record, len);
}

static void a_part_whose_fields_do_not_hold_is_ignored(ctest_t *test) {
    static const unsigned char last_two[4] = {2, 0, 0, 0};
    static const unsigned char reserved_set[4] = {1, 0, 7, 0};
    net_conn *conn = waiting_client(test);
    send_raw(kit_conn_of(1), 10, HTTP_SEND_BYTES + 9u, NULL);
    send_raw(kit_conn_of(1), 10, HTTP_SEND_BYTES - 1u, NULL);
    send_raw(kit_conn_of(1), HTTP_SEND_TAIL_MAX + 1u, HTTP_SEND_BYTES + 10u, NULL);
    send_raw(kit_conn_of(1), 10, HTTP_SEND_BYTES + 10u, last_two);
    send_raw(kit_conn_of(1), 10, HTTP_SEND_BYTES + 10u, reserved_set);
    send_raw(kit_conn_of(1) + ((uint64_t)1 << 32), 10, HTTP_SEND_BYTES + 10u, NULL);
    CHECK(test, socket_kit_deliver(KIND_SEND, false, NULL, HTTP_SEND_BYTES + 10u));
    CHECK_EQ_U64(test, kit_turns(1), 1);
    CHECK_EQ_U64(test, conn->out_len, 0);
    CHECK(test, !conn->closed);
    send_raw(kit_conn_of(1), 10, HTTP_SEND_BYTES + 10u, NULL);
    CHECK_EQ_U64(test, kit_turns(2), 2);
    CHECK_EQ_U64(test, conn->out_len, 10);
    CHECK(test, conn->closed);
}

static void a_part_for_a_conn_with_no_slot_is_dropped_and_counted(ctest_t *test) {
    (void)waiting_client(test);
    CHECK(test, kit_send_part(kit_conn_of(9), (kit_span){0, PART, PART}, 0));
    CHECK(test, kit_send_part(kit_conn_of(9), (kit_span){0, PART, PART}, 1));
    CHECK(test, kit_send_part(kit_conn_of(9) + ((uint64_t)1 << 32), (kit_span){0, PART, PART}, 1));
    CHECK(test, socket_kit_run());
    CHECK_EQ_U64(test, kit_front.closed, 0);
    CHECK_EQ_U64(test, kit_front.closed_of[9], 0);
    CHECK_EQ_U64(test, kit_sock.dropped, 2);
}

static void a_part_after_the_last_writes_nothing_and_is_counted(ctest_t *test) {
    net_conn *conn = waiting_client(test);
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){0, PART, PART}, 1));
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){PART, 0, PART}, 1));
    CHECK_EQ_U64(test, kit_turns(2), 2);
    CHECK_EQ_U64(test, conn->out_len, PART);
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){PART, 0, PART}, 1));
    CHECK_EQ_U64(test, kit_turns(1), 1);
    CHECK_EQ_U64(test, conn->out_len, PART);
    CHECK_EQ_U64(test, kit_front.closed_of[1], 1);
    CHECK_EQ_U64(test, kit_front.reason_of[1], HTTP_CLOSED_SENT);
    CHECK_EQ_U64(test, kit_front.sent_of[1], PART);
    CHECK_EQ_U64(test, kit_sock.dropped, 1);
}

static void a_part_after_last_pushes_no_second_notice(ctest_t *test) {
    net_conn *conn = waiting_client(test);
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){0, PART, PART}, 1));
    CHECK_EQ_U64(test, kit_turns(2), 2);
    CHECK(test, conn->closed);
    CHECK_EQ_U64(test, kit_front.closed_of[1], 1);
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){PART, 0, PART}, 1));
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){0, PART, PART}, 1));
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){PART, 0, PART}, 0));
    CHECK_EQ_U64(test, kit_turns(3), 3);
    CHECK(test, socket_kit_run());
    CHECK_EQ_U64(test, kit_front.closed, 1);
    CHECK_EQ_U64(test, kit_front.closed_of[1], 1);
    CHECK_EQ_U64(test, kit_front.reason_of[1], HTTP_CLOSED_SENT);
    CHECK_EQ_U64(test, kit_front.sent_of[1], PART);
    CHECK_EQ_U64(test, conn->out_len, PART);
    CHECK_EQ_U64(test, kit_sock.dropped, 3);
}

static void a_part_for_a_closed_conn_is_counted(ctest_t *test) {
    net_conn *conn = waiting_client(test);
    net_reset_at(conn, socket_kit_now());
    CHECK_EQ_U64(test, kit_turns(2), 2);
    CHECK(test, conn->closed);
    CHECK_EQ_U64(test, kit_front.reason_of[1], HTTP_CLOSED_PEER_GONE);
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){0, PART, PART}, 0));
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){0, PART, PART}, 1));
    CHECK(test, kit_send_again(kit_conn_of(1), (kit_span){0, PART, PART}, 1));
    CHECK_EQ_U64(test, kit_turns(2), 2);
    CHECK(test, socket_kit_run());
    CHECK_EQ_U64(test, kit_front.closed, 1);
    CHECK_EQ_U64(test, kit_front.closed_of[1], 1);
    CHECK_EQ_U64(test, kit_sock.dropped, 2);
    CHECK_EQ_U64(test, conn->out_len, 0);
}

static void the_count_of_dropped_parts_stops_at_its_limit(ctest_t *test) {
    (void)waiting_client(test);
    kit_sock.dropped = UINT32_MAX - 1u;
    CHECK(test, kit_send_part(kit_conn_of(7), (kit_span){0, PART, PART}, 1));
    CHECK_EQ_U64(test, kit_sock.dropped, UINT32_MAX);
    CHECK(test, kit_send_part(kit_conn_of(7), (kit_span){0, PART, PART}, 1));
    CHECK_EQ_U64(test, kit_sock.dropped, UINT32_MAX);
    CHECK(test, socket_kit_run());
    CHECK_EQ_U64(test, kit_front.closed, 0);
}

static void a_client_that_never_reads_is_closed_after_ten_seconds(ctest_t *test) {
    net_conn *conn = waiting_client(test);
    uint64_t sent_at = socket_kit_now();
    conn->window = 100;
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){0, PART, PART}, 1));
    for (uint32_t turn = 0; turn < 40 && !conn->closed; turn++) (void)kit_turn();
    CHECK(test, conn->closed);
    CHECK_EQ_U64(test, conn->closed_ms - sent_at, SOCK_SEND_MS);
    CHECK_EQ_U64(test, conn->out_len, 100);
    CHECK_EQ_U64(test, kit_front.reason_of[1], HTTP_CLOSED_SEND_FAILED);
    CHECK_EQ_U64(test, kit_front.sent_of[1], 100);
}

static void a_slow_client_and_parts_beyond_the_buffer_fail_after_ten_seconds(ctest_t *test) {
    net_conn *conn = waiting_client(test);
    uint64_t sent_at = socket_kit_now();
    conn->window = 100;
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){0, 0, HTTP_SEND_TAIL_MAX}, 0));
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){HTTP_SEND_TAIL_MAX, 0, HTTP_SEND_TAIL_MAX}, 1));
    CHECK(test, conn->closed);
    CHECK_EQ_U64(test, conn->closed_ms - sent_at, SOCK_SEND_MS);
    CHECK(test, socket_kit_run());
    CHECK_EQ_U64(test, kit_front.reason_of[1], HTTP_CLOSED_SEND_FAILED);
    CHECK_EQ_U64(test, kit_front.sent_of[1], 100);
}

static void a_reset_in_the_middle_of_the_reply_is_send_failed(ctest_t *test) {
    net_conn *conn = waiting_client(test);
    conn->window = 100;
    net_reset_at(conn, socket_kit_now() + 3000);
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){0, PART, PART}, 1));
    for (uint32_t turn = 0; turn < 20 && !conn->closed; turn++) (void)kit_turn();
    CHECK_EQ_U64(test, conn->out_len, 100);
    CHECK_EQ_U64(test, kit_turns(1), 1);
    CHECK_EQ_U64(test, kit_front.reason_of[1], HTTP_CLOSED_SEND_FAILED);
}

static void a_reset_before_the_answer_is_peer_gone_and_a_half_close_is_not(ctest_t *test) {
    net_conn *gone = waiting_client(test);
    net_conn *half = kit_client_plan('S', 0);
    net_reset_at(gone, socket_kit_now());
    net_end(half);
    CHECK_EQ_U64(test, kit_turns(3), 3);
    CHECK(test, gone->closed && !half->closed);
    CHECK_EQ_U64(test, kit_front.reason_of[1], HTTP_CLOSED_PEER_GONE);
    CHECK_EQ_U64(test, kit_front.sent_of[1], 0);
    CHECK(test, kit_send_part(kit_conn_of(2), (kit_span){0, PART, PART}, 1));
    CHECK_EQ_U64(test, kit_turns(2), 2);
    CHECK(test, kit_answer_is(half, 2, PART));
    CHECK_EQ_U64(test, kit_front.reason_of[2], HTTP_CLOSED_SENT);
}

static void no_last_part_within_110_seconds_is_timeout(ctest_t *test) {
    net_conn *conn = waiting_client(test);
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){0, 0, PART}, 0));
    for (uint32_t turn = 0; turn < 400 && !conn->closed; turn++) (void)kit_turn();
    CHECK(test, conn->closed);
    CHECK_EQ_U64(test, conn->closed_ms - conn->accepted_ms, SOCK_HOLD_MS);
    CHECK_EQ_U64(test, conn->out_len, PART);
    CHECK_EQ_U64(test, kit_front.reason_of[1], HTTP_CLOSED_TIMEOUT);
    CHECK_EQ_U64(test, kit_front.sent_of[1], PART);
}

static void plans_through_the_host_close_as_their_parts_say(ctest_t *test) {
    net_conn *conns[2];
    socket_kit_reset();
    CHECK(test, kit_start());
    conns[0] = kit_client_plan('Z', 500);
    conns[1] = kit_client_plan('N', 500);
    for (uint32_t turn = 0; turn < 400 && !conns[1]->closed; turn++) (void)kit_turn();
    CHECK(test, kit_answer_is(conns[0], 1, 500));
    CHECK(test, kit_answer_is(conns[1], 2, 500));
    CHECK_EQ_U64(test, kit_front.reason_of[1], HTTP_CLOSED_SENT);
    CHECK_EQ_U64(test, kit_front.reason_of[2], HTTP_CLOSED_TIMEOUT);
    CHECK_EQ_U64(test, kit_front.closed, 2);
}

CTEST_SUITE("socket_send", {"parts_in_order_are_one_answer_and_one_closed", parts_in_order_are_one_answer_and_one_closed},
            {"a_part_out_of_order_or_repeated_is_ignored", a_part_out_of_order_or_repeated_is_ignored},
            {"a_part_past_its_total_or_a_short_last_is_ignored", a_part_past_its_total_or_a_short_last_is_ignored},
            {"a_part_whose_fields_do_not_hold_is_ignored", a_part_whose_fields_do_not_hold_is_ignored},
            {"a_part_for_a_conn_with_no_slot_is_dropped_and_counted", a_part_for_a_conn_with_no_slot_is_dropped_and_counted},
            {"a_part_after_the_last_writes_nothing_and_is_counted", a_part_after_the_last_writes_nothing_and_is_counted},
            {"a_part_after_last_pushes_no_second_notice", a_part_after_last_pushes_no_second_notice},
            {"a_part_for_a_closed_conn_is_counted", a_part_for_a_closed_conn_is_counted},
            {"the_count_of_dropped_parts_stops_at_its_limit", the_count_of_dropped_parts_stops_at_its_limit},
            {"a_client_that_never_reads_is_closed_after_ten_seconds", a_client_that_never_reads_is_closed_after_ten_seconds},
            {"a_slow_client_and_parts_beyond_the_buffer_fail_after_ten_seconds",
             a_slow_client_and_parts_beyond_the_buffer_fail_after_ten_seconds},
            {"a_reset_in_the_middle_of_the_reply_is_send_failed", a_reset_in_the_middle_of_the_reply_is_send_failed},
            {"a_reset_before_the_answer_is_peer_gone_and_a_half_close_is_not",
             a_reset_before_the_answer_is_peer_gone_and_a_half_close_is_not},
            {"no_last_part_within_110_seconds_is_timeout", no_last_part_within_110_seconds_is_timeout},
            {"plans_through_the_host_close_as_their_parts_say", plans_through_the_host_close_as_their_parts_say})
