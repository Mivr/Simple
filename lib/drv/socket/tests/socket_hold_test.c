#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/socket/tests/fixture.h"

enum { SECOND_MS = 1000, LOW_FREE = 1000, CUT = 20, PART = 300, LOW_SPACE_MS = 130000, TURNS_MOST = 2000 };

static const char failed[] = "HTTP/1.1 500 Internal Server Error\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";

static char first_text[256];
static char second_text[256];

static void started(ctest_t *test) {
    socket_kit_reset();
    CHECK(test, kit_start());
}

static net_conn *partial(const char *text, uint32_t len) {
    net_conn *conn = net_arrive(socket_kit_now());
    net_give_at(conn, socket_kit_now(), text, len - CUT);
    return conn;
}

static void turn_until(uint64_t moment) {
    for (uint32_t turn = 0; turn < TURNS_MOST && socket_kit_now() < moment; turn++) (void)kit_turn();
}

static void go_low(ctest_t *test) {
    kit_set_free_bytes(LOW_FREE);
    CHECK_EQ_I64(test, kit_turn(), DRVLOOP_LOW_SPACE);
}

static void low_space_for(ctest_t *test, uint64_t millis) {
    go_low(test);
    turn_until(socket_kit_now() + millis);
}

static void a_mid_read_slot_survives_a_held_input_past_the_request_deadline(ctest_t *test) {
    uint32_t first_len = socket_kit_request('A', PART, first_text, sizeof first_text);
    uint32_t second_len = socket_kit_request('A', PART + 1u, second_text, sizeof second_text);
    net_conn *held;
    net_conn *frozen;
    started(test);
    held = partial(first_text, first_len);
    frozen = partial(second_text, second_len);
    CHECK_EQ_U64(test, kit_turns(1), 1);
    CHECK(test, held->accepted && frozen->accepted);
    go_low(test);
    net_give_at(held, socket_kit_now(), first_text + first_len - CUT, CUT);
    net_give_at(frozen, socket_kit_now() + SECOND_MS, second_text + second_len - CUT, CUT);
    turn_until(socket_kit_now() + 3u * SOCK_REQUEST_MS / 2u);
    CHECK(test, drv_inlet_holding(&kit_sock.inlet));
    CHECK(test, !frozen->closed);
    CHECK_EQ_U64(test, frozen->in_taken, second_len - CUT);
    kit_set_free_bytes(UINT64_MAX);
    CHECK_EQ_U64(test, kit_turns(6), 6);
    CHECK(test, kit_answer_is(held, 1, PART));
    CHECK(test, kit_answer_is(frozen, 2, PART + 1u));
    CHECK_EQ_U64(test, kit_front.received, 2);
    CHECK_EQ_U64(test, kit_front.reason_of[2], HTTP_CLOSED_SENT);
}

static void a_slot_mid_read_still_ends_at_its_deadline_when_it_may_read(ctest_t *test) {
    uint32_t len = socket_kit_request('A', PART, first_text, sizeof first_text);
    net_conn *conn;
    started(test);
    conn = partial(first_text, len);
    CHECK_EQ_U64(test, kit_turns(1), 1);
    turn_until(conn->accepted_ms + SOCK_REQUEST_MS + SECOND_MS);
    CHECK(test, conn->closed);
    CHECK_EQ_U64(test, conn->closed_ms - conn->accepted_ms, SOCK_REQUEST_MS);
    CHECK_EQ_U64(test, kit_front.received, 0);
}

static net_conn *waiting(ctest_t *test, char plan) {
    net_conn *conn;
    started(test);
    conn = kit_client_plan(plan, PART);
    CHECK_EQ_U64(test, kit_turns(2), 2);
    CHECK_EQ_U64(test, kit_front.received, 1);
    return conn;
}

static void a_waiting_slot_survives_low_space_longer_than_its_hold(ctest_t *test) {
    net_conn *conn = waiting(test, 'S');
    low_space_for(test, LOW_SPACE_MS);
    CHECK(test, socket_kit_now() - conn->accepted_ms > SOCK_HOLD_MS);
    CHECK(test, !conn->closed);
    CHECK_EQ_U64(test, kit_front.closed, 0);
    kit_set_free_bytes(UINT64_MAX);
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){0, PART, PART}, 1));
    CHECK_EQ_U64(test, kit_turns(3), 3);
    CHECK(test, kit_answer_is(conn, 1, PART));
    CHECK_EQ_U64(test, kit_front.closed_of[1], 1);
    CHECK_EQ_U64(test, kit_front.reason_of[1], HTTP_CLOSED_SENT);
}

static void the_hold_counts_again_once_space_returns(ctest_t *test) {
    net_conn *conn = waiting(test, 'S');
    uint64_t low_from = socket_kit_now();
    uint64_t low_for;
    low_space_for(test, LOW_SPACE_MS);
    kit_set_free_bytes(UINT64_MAX);
    low_for = socket_kit_now() - low_from;
    turn_until(conn->accepted_ms + low_for + SOCK_HOLD_MS + SECOND_MS);
    CHECK(test, conn->closed);
    CHECK(test, conn->closed_ms - conn->accepted_ms >= low_for + SOCK_HOLD_MS - SECOND_MS);
    CHECK(test, conn->closed_ms - conn->accepted_ms <= low_for + SOCK_HOLD_MS + SECOND_MS);
    CHECK_EQ_U64(test, kit_front.reason_of[1], HTTP_CLOSED_TIMEOUT);
}

static void a_sending_slot_without_its_last_part_survives_low_space(ctest_t *test) {
    net_conn *conn = waiting(test, 'N');
    CHECK_EQ_U64(test, conn->out_len, PART);
    low_space_for(test, LOW_SPACE_MS);
    CHECK(test, !conn->closed);
    kit_set_free_bytes(UINT64_MAX);
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){PART, PART, 0}, 1));
    CHECK_EQ_U64(test, kit_turns(3), 3);
    CHECK(test, conn->closed);
    CHECK(test, kit_answer_is(conn, 1, PART));
    CHECK_EQ_U64(test, kit_front.reason_of[1], HTTP_CLOSED_SENT);
}

static void a_refused_front_step_on_a_refused_request_gets_the_bare_500(ctest_t *test) {
    net_conn *conn;
    started(test);
    conn = kit_client(socket_kit_now(), kit_built, kit_post("/broken", "", "{}", 2));
    net_end_at(conn, socket_kit_now() + PART);
    for (uint32_t turn = 0; turn < 20 && !conn->closed; turn++) (void)kit_turn();
    CHECK(test, kit_reply_is(conn, (const unsigned char *)failed, sizeof failed - 1u));
    CHECK_EQ_U64(test, kit_turns(1), 1);
    CHECK_EQ_U64(test, kit_front.refused, 1);
    CHECK_EQ_U64(test, kit_front.received, 0);
    CHECK_EQ_U64(test, kit_front.closed_of[1], 1);
    CHECK_EQ_U64(test, kit_front.reason_of[1], HTTP_CLOSED_SENT);
}

static void the_refused_outlet_is_learned_once_and_short_is_not_learned(ctest_t *test) {
    http_refused record;
    uint64_t learned;
    (void)waiting(test, 'S');
    memset(&record, 0, sizeof record);
    record.conn = kit_conn_of(1);
    kit_sock.connections[0].request_seq = 0;
    CHECK(test, socket_kit_deliver(KIND_REFUSED, true, &record, sizeof record));
    CHECK_EQ_U64(test, kit_sock.connections[0].request_seq, 0);
    CHECK(test, socket_kit_deliver(KIND_REFUSED, false, &record, sizeof record - 1u));
    CHECK_EQ_U64(test, kit_sock.connections[0].request_seq, 0);
    CHECK(test, socket_kit_deliver(KIND_REFUSED, false, &record, sizeof record));
    learned = kit_sock.connections[0].request_seq;
    CHECK(test, learned != 0);
    CHECK(test, socket_kit_deliver(KIND_REFUSED, false, &record, sizeof record));
    CHECK_EQ_U64(test, kit_sock.connections[0].request_seq, learned);
    record.conn = kit_conn_of(2);
    CHECK(test, socket_kit_deliver(KIND_REFUSED, false, &record, sizeof record));
    CHECK_EQ_U64(test, kit_sock.connections[1].request_seq, 0);
}

CTEST_SUITE("socket_hold",
            {"a_mid_read_slot_survives_a_held_input_past_the_request_deadline",
             a_mid_read_slot_survives_a_held_input_past_the_request_deadline},
            {"a_slot_mid_read_still_ends_at_its_deadline_when_it_may_read",
             a_slot_mid_read_still_ends_at_its_deadline_when_it_may_read},
            {"a_waiting_slot_survives_low_space_longer_than_its_hold", a_waiting_slot_survives_low_space_longer_than_its_hold},
            {"the_hold_counts_again_once_space_returns", the_hold_counts_again_once_space_returns},
            {"a_sending_slot_without_its_last_part_survives_low_space",
             a_sending_slot_without_its_last_part_survives_low_space},
            {"a_refused_front_step_on_a_refused_request_gets_the_bare_500",
             a_refused_front_step_on_a_refused_request_gets_the_bare_500},
            {"the_refused_outlet_is_learned_once_and_short_is_not_learned",
             the_refused_outlet_is_learned_once_and_short_is_not_learned})
