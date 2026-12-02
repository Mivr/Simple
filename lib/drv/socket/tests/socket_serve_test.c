#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/socket/tests/fixture.h"

static void started(ctest_t *test) {
    fx_reset();
    CHECK(test, fx_start());
}

static void one_request_gets_its_answer_and_one_closed(ctest_t *test) {
    net_conn *client;
    started(test);
    client = fx_client_plan('A', 300);
    CHECK_EQ_U64(test, fx_turns(3), 3);
    CHECK(test, fx_answer_is(client, 1, 300));
    CHECK(test, client->closed);
    CHECK_EQ_U64(test, fx_front.received, 1);
    CHECK_EQ_U64(test, fx_front.received_of[1], 1);
    CHECK_EQ_U64(test, fx_front.closed, 1);
    CHECK_EQ_U64(test, fx_front.reason_of[1], HTTP_CLOSED_SENT);
    CHECK_EQ_U64(test, fx_front.sent_of[1], 300);
    CHECK(test, fx_driver_zero());
}

static void a_long_answer_in_four_parts_is_one_reply(ctest_t *test) {
    net_conn *client;
    started(test);
    client = fx_client_plan('M', FIXTURE_ANSWER_MAX);
    CHECK_EQ_U64(test, fx_turns(4), 4);
    CHECK(test, fx_answer_is(client, 1, FIXTURE_ANSWER_MAX));
    CHECK(test, client->closed);
    CHECK_EQ_U64(test, fx_front.sent_of[1], FIXTURE_ANSWER_MAX);
    CHECK_EQ_U64(test, fx_front.closed, 1);
}

static void four_connections_are_served_at_once_and_a_fifth_waits(ctest_t *test) {
    net_conn *clients[5];
    started(test);
    for (uint32_t index = 0; index < 5; index++) clients[index] = fx_client_plan('S', 0);
    CHECK_EQ_U64(test, fx_turns(2), 2);
    for (uint32_t index = 0; index < 4; index++) CHECK(test, clients[index]->accepted);
    CHECK(test, !clients[4]->accepted);
    CHECK_EQ_U64(test, fx_front.received, 4);
    CHECK(test, fx_send_part(fx_conn_of(2), 0, 100, 100, 1));
    CHECK_EQ_U64(test, fx_turns(2), 2);
    CHECK(test, fx_answer_is(clients[1], 2, 100));
    CHECK(test, clients[4]->accepted);
    CHECK_EQ_U64(test, fx_front.received, 5);
    CHECK_EQ_U64(test, fx_front.received_of[5], 1);
}

CTEST_SUITE("socket_serve", {"one_request_gets_its_answer_and_one_closed", one_request_gets_its_answer_and_one_closed},
            {"a_long_answer_in_four_parts_is_one_reply", a_long_answer_in_four_parts_is_one_reply},
            {"four_connections_are_served_at_once_and_a_fifth_waits",
             four_connections_are_served_at_once_and_a_fifth_waits})
