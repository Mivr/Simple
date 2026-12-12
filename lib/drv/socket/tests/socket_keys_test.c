#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/socket/tests/fixture.h"
#include "lib/edge/access/tests/edgekit.h"
#include "lib/edge/tokencheck/tokencheck.h"

enum { SECOND_MS = 1000, PART = 300, TURNS_MOST = 4000, HEADER_BYTES = 2048 };

static const char plan_body[] = "A000300";

static signin_pace pace;
static const signin_store unfetched;
static char header[HEADER_BYTES];

static void armed(ctest_t *test, uint8_t in_flight, uint8_t slots) {
    edge_access_config *named;
    socket_kit_reset();
    CHECK(test, edgekit_setup(EDGEKIT_NORMAL, EDGEKIT_MODE_ENFORCE));
    CHECK(test, kit_start());
    named = edgekit_config();
    kit_sock.config.edge.issuer = named->issuer;
    kit_sock.config.edge.audience = named->audience;
    kit_sock.config.edge.reader_client_id = named->reader_client_id;
    simclock_wall_set(&socket_kit_clock, EDGEKIT_NOW, 0);
    memset(&pace, 0, sizeof pace);
    pace.in_flight = in_flight;
    pace.hold_slots = slots;
    kit_pace = &pace;
    kit_keys = &unfetched;
}

static net_conn *token_client(edgekit_token token) {
    core_str_t text = edgekit_token_text(token);
    uint32_t len;
    snprintf(header, sizeof header, "Cf-Access-Jwt-Assertion: %.*s\r\n", (int)text.len, text.ptr);
    len = kit_post("/mcp", header, plan_body, sizeof plan_body - 1u);
    return kit_client(socket_kit_now(), kit_built, len);
}

static void turn_until(uint64_t moment) {
    for (uint32_t turn = 0; turn < TURNS_MOST && socket_kit_now() < moment; turn++) (void)kit_turn();
}

static net_conn *held(ctest_t *test, edgekit_token token) {
    net_conn *conn = token_client(token);
    CHECK_EQ_U64(test, kit_turns(3), 3);
    CHECK(test, conn->accepted);
    CHECK(test, !conn->closed);
    CHECK_EQ_U64(test, kit_front.received + kit_front.refused, 0);
    return conn;
}

static void a_token_waiting_for_keys_is_held_and_admitted_when_they_land(ctest_t *test) {
    net_conn *conn;
    armed(test, 1, 1);
    conn = held(test, EDGEKIT_PERSON);
    kit_keys = edgekit_keys();
    pace.in_flight = 0;
    CHECK_EQ_U64(test, kit_turns(6), 6);
    CHECK_EQ_U64(test, kit_front.received, 1);
    CHECK_EQ_U64(test, kit_front.verdict_of[1], EDGETOKEN_OK);
    CHECK(test, kit_answer_is(conn, 1, PART));
    CHECK(test, kit_driver_zero());
}

static void a_token_of_an_unknown_kid_is_held_while_keys_are_fetched(ctest_t *test) {
    armed(test, 1, 1);
    kit_keys = edgekit_keys();
    (void)held(test, EDGEKIT_UNKNOWN_KID);
    pace.in_flight = 0;
    CHECK_EQ_U64(test, kit_turns(6), 6);
    CHECK_EQ_U64(test, kit_front.received, 1);
    CHECK_EQ_U64(test, kit_front.verdict_of[1], EDGETOKEN_E_KID_UNKNOWN);
}

static void a_failed_fetch_releases_the_held_slot_at_that_turn(ctest_t *test) {
    net_conn *conn;
    uint64_t ended;
    armed(test, 1, 1);
    conn = held(test, EDGEKIT_PERSON);
    pace.in_flight = 0;
    ended = socket_kit_now();
    (void)kit_turn();
    CHECK_EQ_U64(test, kit_front.received, 1);
    CHECK_EQ_U64(test, kit_front.verdict_of[1], EDGETOKEN_E_NO_KEYS);
    CHECK(test, socket_kit_now() - ended < SECOND_MS);
    CHECK(test, socket_kit_now() - conn->accepted_ms < SOCK_KEYS_MS);
}

static void a_held_slot_is_released_at_its_deadline(ctest_t *test) {
    net_conn *conn;
    armed(test, 1, 1);
    conn = held(test, EDGEKIT_PERSON);
    turn_until(conn->accepted_ms + SOCK_KEYS_MS - SECOND_MS);
    CHECK_EQ_U64(test, kit_front.received, 0);
    turn_until(conn->accepted_ms + SOCK_KEYS_MS + SECOND_MS);
    CHECK_EQ_U64(test, kit_front.received, 1);
    CHECK_EQ_U64(test, kit_front.verdict_of[1], EDGETOKEN_E_NO_KEYS);
}

static void past_the_cap_a_token_is_not_held(ctest_t *test) {
    armed(test, 1, 1);
    (void)held(test, EDGEKIT_PERSON);
    (void)token_client(EDGEKIT_PERSON);
    CHECK_EQ_U64(test, kit_turns(3), 3);
    CHECK_EQ_U64(test, kit_front.received_of[1], 0);
    CHECK_EQ_U64(test, kit_front.received_of[2], 1);
    CHECK_EQ_U64(test, kit_front.verdict_of[2], EDGETOKEN_E_NO_KEYS);
}

static void no_slots_means_no_hold(ctest_t *test) {
    armed(test, 1, 0);
    (void)token_client(EDGEKIT_PERSON);
    CHECK_EQ_U64(test, kit_turns(3), 3);
    CHECK_EQ_U64(test, kit_front.received, 1);
    CHECK_EQ_U64(test, kit_front.verdict_of[1], EDGETOKEN_E_NO_KEYS);
}

static void without_a_fetch_in_flight_nothing_is_held(ctest_t *test) {
    armed(test, 0, 1);
    (void)token_client(EDGEKIT_PERSON);
    CHECK_EQ_U64(test, kit_turns(3), 3);
    CHECK_EQ_U64(test, kit_front.received, 1);
    CHECK_EQ_U64(test, kit_front.verdict_of[1], EDGETOKEN_E_NO_KEYS);
}

static void a_malformed_token_is_not_held(ctest_t *test) {
    armed(test, 1, 1);
    (void)token_client(EDGEKIT_GARBAGE);
    (void)token_client(EDGEKIT_ALG_NONE);
    CHECK_EQ_U64(test, kit_turns(4), 4);
    CHECK_EQ_U64(test, kit_front.refused, 2);
    CHECK_EQ_U64(test, kit_front.status_of[1], 403);
    CHECK_EQ_U64(test, kit_front.status_of[2], 403);
}

static void a_held_slot_whose_peer_resets_is_dropped_quietly(ctest_t *test) {
    net_conn *conn;
    armed(test, 1, 1);
    conn = held(test, EDGEKIT_PERSON);
    net_reset_at(conn, socket_kit_now());
    CHECK_EQ_U64(test, kit_turns(3), 3);
    CHECK(test, conn->closed);
    pace.in_flight = 0;
    CHECK_EQ_U64(test, kit_turns(3), 3);
    CHECK_EQ_U64(test, kit_front.received + kit_front.refused + kit_front.closed, 0);
    CHECK(test, kit_driver_zero());
}

static void a_held_slot_whose_peer_ends_its_side_is_still_answered(ctest_t *test) {
    net_conn *conn;
    armed(test, 1, 1);
    conn = held(test, EDGEKIT_PERSON);
    net_end_at(conn, socket_kit_now());
    CHECK_EQ_U64(test, kit_turns(3), 3);
    kit_keys = edgekit_keys();
    pace.in_flight = 0;
    CHECK_EQ_U64(test, kit_turns(6), 6);
    CHECK_EQ_U64(test, kit_front.received, 1);
    CHECK(test, kit_answer_is(conn, 1, PART));
}

static void after_a_restart_the_file_holds_only_the_final_received(ctest_t *test) {
    armed(test, 1, 1);
    (void)held(test, EDGEKIT_PERSON);
    kit_keys = edgekit_keys();
    pace.in_flight = 0;
    CHECK_EQ_U64(test, kit_turns(6), 6);
    CHECK_EQ_U64(test, kit_front.received, 1);
    kit_reset_front();
    CHECK(test, kit_restart());
    CHECK_EQ_U64(test, kit_front.received, 1);
    CHECK_EQ_U64(test, kit_front.verdict_of[1], EDGETOKEN_OK);
}

CTEST_SUITE("socket_keys",
            {"a_token_waiting_for_keys_is_held_and_admitted_when_they_land",
             a_token_waiting_for_keys_is_held_and_admitted_when_they_land},
            {"a_token_of_an_unknown_kid_is_held_while_keys_are_fetched",
             a_token_of_an_unknown_kid_is_held_while_keys_are_fetched},
            {"a_failed_fetch_releases_the_held_slot_at_that_turn", a_failed_fetch_releases_the_held_slot_at_that_turn},
            {"a_held_slot_is_released_at_its_deadline", a_held_slot_is_released_at_its_deadline},
            {"past_the_cap_a_token_is_not_held", past_the_cap_a_token_is_not_held},
            {"no_slots_means_no_hold", no_slots_means_no_hold},
            {"without_a_fetch_in_flight_nothing_is_held", without_a_fetch_in_flight_nothing_is_held},
            {"a_malformed_token_is_not_held", a_malformed_token_is_not_held},
            {"a_held_slot_whose_peer_resets_is_dropped_quietly", a_held_slot_whose_peer_resets_is_dropped_quietly},
            {"a_held_slot_whose_peer_ends_its_side_is_still_answered",
             a_held_slot_whose_peer_ends_its_side_is_still_answered},
            {"after_a_restart_the_file_holds_only_the_final_received",
             after_a_restart_the_file_holds_only_the_final_received})
