#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/socket/tests/fixture.h"

static const char token[] = "eyJhbGciOiJSUzI1NiIsImtpZCI6Imludml0ZWQifQ.eyJlbWFpbCI6Im5vYm9keUBleGFtcGxlLnRlc3QifQ.c2ln";
static const char token_line[] =
    "Cf-Access-Jwt-Assertion: eyJhbGciOiJSUzI1NiIsImtpZCI6Imludml0ZWQifQ.eyJlbWFpbCI6Im5vYm9keUBleGFtcGxlLnRlc3QifQ.c2ln\r\n";
static const char secret_body[] = "S000000 invented body words 7f3a";

static void started(ctest_t *test) {
    socket_kit_reset();
    CHECK(test, kit_start());
}

static bool holds_request_bytes(void) {
    return kit_driver_holds((const unsigned char *)token, sizeof token - 1u) ||
           kit_driver_holds((const unsigned char *)"invented body words", 19);
}

static char big_body[9000];

static net_conn *token_client_body(const char *path, uint32_t cut, const char *body, uint32_t body_len) {
    uint32_t len = kit_post(path, token_line, body, body_len);
    net_conn *conn = net_arrive(socket_kit_now());
    net_give_at(conn, socket_kit_now(), kit_built, cut != 0 && cut < len ? cut : len);
    return conn;
}

static net_conn *token_client(const char *path, uint32_t cut) {
    return token_client_body(path, cut, secret_body, sizeof secret_body - 1u);
}

static void the_token_is_nowhere_in_the_driver_once_pushed(ctest_t *test) {
    started(test);
    (void)token_client("/mcp", 0);
    CHECK_EQ_U64(test, kit_turns(1), 1);
    CHECK_EQ_U64(test, kit_front.received, 1);
    CHECK(test, !holds_request_bytes());
    CHECK(test, kit_driver_zero());
}

static void no_request_byte_remains_after_an_answer(ctest_t *test) {
    net_conn *conn;
    started(test);
    conn = token_client("/mcp", 0);
    CHECK_EQ_U64(test, kit_turns(1), 1);
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){0, 200, 200}, 1));
    CHECK_EQ_U64(test, kit_turns(2), 2);
    CHECK(test, conn->closed);
    CHECK(test, !holds_request_bytes());
    CHECK(test, kit_driver_zero());
}

static void no_request_byte_remains_after_a_refusal_and_its_drain(ctest_t *test) {
    net_conn *conns[2];
    started(test);
    conns[0] = token_client("/other", 0);
    conns[1] = token_client("/mcp\x01", 0);
    net_give_at(conns[1], socket_kit_now() + 100, token_line, sizeof token_line - 1u);
    for (uint32_t turn = 0; turn < 20 && !(conns[0]->closed && conns[1]->closed); turn++) (void)kit_turn();
    CHECK_EQ_U64(test, kit_front.refused, 2);
    CHECK(test, conns[0]->closed && conns[1]->closed);
    CHECK(test, !holds_request_bytes());
    CHECK(test, kit_driver_zero());
}

static void no_request_byte_remains_after_a_reset_or_a_timeout(ctest_t *test) {
    net_conn *conns[2];
    started(test);
    conns[0] = token_client("/mcp", 150);
    conns[1] = token_client("/mcp", 150);
    CHECK_EQ_U64(test, kit_turns(1), 1);
    CHECK(test, kit_driver_holds((const unsigned char *)"eyJhbGciOiJSUzI1NiIsImtpZCI6Imludml0ZWQifQ", 42));
    net_reset_at(conns[0], socket_kit_now());
    for (uint32_t turn = 0; turn < 30 && !conns[1]->closed; turn++) (void)kit_turn();
    CHECK(test, conns[0]->closed && conns[1]->closed);
    CHECK_EQ_U64(test, kit_front.received + kit_front.refused, 0);
    CHECK(test, !kit_driver_holds((const unsigned char *)"eyJhbGciOiJSUzI1NiIsImtpZCI6Imludml0ZWQifQ", 42));
    CHECK(test, kit_driver_zero());
}

static void no_request_byte_remains_after_a_held_input_goes_in(ctest_t *test) {
    started(test);
    for (uint32_t index = 0; index < 2; index++) {
        net_conn *conn = net_arrive(socket_kit_now());
        net_give_at(conn, socket_kit_now(), kit_built, kit_filler(61440));
    }
    memset(big_body, 'x', sizeof big_body);
    memcpy(big_body, secret_body, sizeof secret_body - 1u);
    (void)token_client_body("/mcp", 0, big_body, sizeof big_body);
    kit_driver_turn(0, true, false);
    CHECK(test, drv_inlet_holding(&kit_sock.inlet));
    CHECK(test, !kit_driver_holds((const unsigned char *)token, sizeof token - 1u));
    CHECK(test, kit_driver_holds((const unsigned char *)"invented body words", 19));
    CHECK(test, socket_kit_run());
    kit_driver_turn(0, true, false);
    CHECK(test, !drv_inlet_holding(&kit_sock.inlet));
    CHECK(test, !holds_request_bytes());
    CHECK(test, kit_driver_zero());
}

static void no_request_byte_remains_after_a_failed_send(ctest_t *test) {
    net_conn *conn;
    started(test);
    conn = token_client("/mcp", 0);
    conn->window = 10;
    CHECK_EQ_U64(test, kit_turns(1), 1);
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){0, 500, 500}, 1));
    for (uint32_t turn = 0; turn < 40 && !conn->closed; turn++) (void)kit_turn();
    CHECK(test, conn->closed);
    CHECK_EQ_U64(test, conn->out_len, 10);
    CHECK(test, kit_driver_zero());
}

CTEST_SUITE("socket_memory", {"the_token_is_nowhere_in_the_driver_once_pushed", the_token_is_nowhere_in_the_driver_once_pushed},
            {"no_request_byte_remains_after_an_answer", no_request_byte_remains_after_an_answer},
            {"no_request_byte_remains_after_a_refusal_and_its_drain", no_request_byte_remains_after_a_refusal_and_its_drain},
            {"no_request_byte_remains_after_a_reset_or_a_timeout", no_request_byte_remains_after_a_reset_or_a_timeout},
            {"no_request_byte_remains_after_a_held_input_goes_in", no_request_byte_remains_after_a_held_input_goes_in},
            {"no_request_byte_remains_after_a_failed_send", no_request_byte_remains_after_a_failed_send})
