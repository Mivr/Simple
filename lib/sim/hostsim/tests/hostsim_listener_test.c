#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/hostsim/tests/fixture.h"

static plis_t listener;

static const char PIECE_ONE[] = "POST /mcp HTTP/1.1\r\nHost: 127.0.0.1\r\nContent-Type: application/json\r\n";
static const char PIECE_TWO[] = "Content-Length: 2\r\n\r\n{}";

static bool listen_alone(void) {
    uint16_t port = HOSTSIM_PORT;
    if (!fix_init() || !plis_init(&listener, hostsim_listener_table(), &fix_sim)) return false;
    return plis_listen(&listener, &port) == PLIS_OK && port == HOSTSIM_PORT;
}

static void t_a_wait_with_nothing_to_watch_sleeps_the_timeout(ctest_t *test) {
    uint64_t began;
    CHECK(test, listen_alone());
    began = hostsim_now(&fix_sim);
    CHECK_EQ_I64(test, plis_wait_some(&listener, 0, 700), PLIS_AGAIN);
    CHECK_EQ_U64(test, hostsim_now(&fix_sim) - began, 700);
    CHECK_EQ_U64(test, hostsim_idle_waits(&fix_sim), 0);
}

static void t_a_client_wakes_the_listener_at_its_arrival(ctest_t *test) {
    uint64_t began;
    uint32_t conn = 9;
    CHECK(test, listen_alone());
    began = hostsim_now(&fix_sim);
    CHECK(test, hostsim_client_at(&fix_sim, began + 300, PIECE_TWO, sizeof PIECE_TWO - 1u) == 1);
    CHECK_EQ_I64(test, plis_wait_some(&listener, PLIS_WATCH_LISTENER, 1000), PLIS_OK);
    CHECK_EQ_U64(test, hostsim_now(&fix_sim) - began, 300);
    CHECK_EQ_I64(test, plis_accept(&listener, &conn), PLIS_OK);
    CHECK_EQ_U64(test, conn, 0);
    CHECK(test, hostsim_client_of(&fix_sim, 1)->accepted);
}

static void t_a_client_left_out_of_the_watch_does_not_wake_it(ctest_t *test) {
    uint64_t began;
    CHECK(test, listen_alone());
    began = hostsim_now(&fix_sim);
    CHECK(test, hostsim_client_at(&fix_sim, began, PIECE_TWO, sizeof PIECE_TWO - 1u) == 1);
    CHECK_EQ_I64(test, plis_wait_some(&listener, 0, 500), PLIS_AGAIN);
    CHECK_EQ_U64(test, hostsim_now(&fix_sim) - began, 500);
    CHECK_EQ_I64(test, plis_wait_some(&listener, PLIS_WATCH_LISTENER, 500), PLIS_OK);
    CHECK_EQ_U64(test, hostsim_now(&fix_sim) - began, 500);
}

static void t_a_chunk_comes_due_at_its_time(ctest_t *test) {
    uint32_t conn = 9;
    unsigned char buffer[256];
    size_t got = 0;
    uint64_t began;
    CHECK(test, listen_alone());
    began = hostsim_now(&fix_sim);
    CHECK(test, hostsim_client_at(&fix_sim, began, PIECE_ONE, sizeof PIECE_ONE - 1u) == 1);
    CHECK(test, hostsim_client_more(&fix_sim, 1, began + 400, (core_str_t){PIECE_TWO, sizeof PIECE_TWO - 1u}));
    CHECK_EQ_I64(test, plis_accept(&listener, &conn), PLIS_OK);
    CHECK_EQ_I64(test, plis_recv(&listener, conn, buffer, sizeof buffer, &got), PLIS_OK);
    CHECK_EQ_U64(test, got, sizeof PIECE_ONE - 1u);
    CHECK_EQ_I64(test, plis_recv(&listener, conn, buffer, sizeof buffer, &got), PLIS_AGAIN);
    CHECK_EQ_I64(test, plis_wait_some(&listener, 1u << conn, 1000), PLIS_OK);
    CHECK_EQ_U64(test, hostsim_now(&fix_sim) - began, 400);
    CHECK_EQ_I64(test, plis_recv(&listener, conn, buffer, sizeof buffer, &got), PLIS_OK);
    CHECK_EQ_U64(test, got, sizeof PIECE_TWO - 1u);
}

static void t_an_end_and_a_reset_reach_the_reader(ctest_t *test) {
    uint32_t conn = 9;
    unsigned char buffer[64];
    size_t got = 7;
    CHECK(test, listen_alone());
    CHECK(test, hostsim_client_at(&fix_sim, hostsim_now(&fix_sim), PIECE_TWO, sizeof PIECE_TWO - 1u) == 1);
    CHECK(test, hostsim_client_end(&fix_sim, 1, hostsim_now(&fix_sim)));
    CHECK(test, hostsim_client_at(&fix_sim, hostsim_now(&fix_sim), NULL, 0) == 2);
    CHECK(test, hostsim_client_reset(&fix_sim, 2, hostsim_now(&fix_sim)));
    CHECK_EQ_I64(test, plis_accept(&listener, &conn), PLIS_OK);
    CHECK_EQ_I64(test, plis_recv(&listener, conn, buffer, sizeof buffer, &got), PLIS_OK);
    CHECK_EQ_I64(test, plis_recv(&listener, conn, buffer, sizeof buffer, &got), PLIS_OK);
    CHECK_EQ_U64(test, got, 0);
    CHECK_EQ_I64(test, plis_accept(&listener, &conn), PLIS_OK);
    CHECK_EQ_I64(test, plis_recv(&listener, conn, buffer, sizeof buffer, &got), PLIS_NET);
    CHECK_EQ_I64(test, plis_send(&listener, conn, buffer, 1, &got), PLIS_NET);
}

static void t_closing_the_listener_refuses_the_waiting_clients(ctest_t *test) {
    CHECK(test, listen_alone());
    CHECK(test, hostsim_client_at(&fix_sim, hostsim_now(&fix_sim), PIECE_TWO, sizeof PIECE_TWO - 1u) == 1);
    CHECK(test, hostsim_client_at(&fix_sim, hostsim_now(&fix_sim) + 5000, PIECE_TWO, sizeof PIECE_TWO - 1u) == 2);
    CHECK_EQ_I64(test, plis_close(&listener), PLIS_OK);
    CHECK(test, hostsim_client_of(&fix_sim, 1)->refused);
    CHECK(test, hostsim_settled(&fix_sim, 1));
    CHECK(test, !hostsim_client_of(&fix_sim, 2)->refused);
    CHECK(test, !hostsim_settled(&fix_sim, 2));
}

static void t_a_refused_client_is_never_accepted_again(ctest_t *test) {
    uint16_t port = HOSTSIM_PORT;
    uint32_t conn = 9;
    CHECK(test, listen_alone());
    CHECK(test, hostsim_client_at(&fix_sim, hostsim_now(&fix_sim), PIECE_TWO, sizeof PIECE_TWO - 1u) == 1);
    CHECK_EQ_I64(test, plis_close(&listener), PLIS_OK);
    CHECK_EQ_I64(test, plis_listen(&listener, &port), PLIS_OK);
    CHECK_EQ_I64(test, plis_wait_some(&listener, PLIS_WATCH_LISTENER, 300), PLIS_AGAIN);
    CHECK_EQ_I64(test, plis_accept(&listener, &conn), PLIS_AGAIN);
    CHECK(test, !hostsim_client_of(&fix_sim, 1)->accepted);
    CHECK(test, hostsim_client_of(&fix_sim, 1)->refused);
}

static void t_a_slow_client_is_served_without_a_spin(ctest_t *test) {
    uint64_t began;
    CHECK(test, fix_init());
    CHECK_EQ_I64(test, fix_start(), HOSTSIM_RUNNING);
    CHECK_EQ_I64(test, hostsim_quiesce(&fix_sim), HOSTSIM_RUNNING);
    began = hostsim_now(&fix_sim);
    CHECK(test, hostsim_client_at(&fix_sim, began, PIECE_ONE, sizeof PIECE_ONE - 1u) == 1);
    CHECK(test, hostsim_client_more(&fix_sim, 1, began + 4500, (core_str_t){PIECE_TWO, sizeof PIECE_TWO - 1u}));
    CHECK_EQ_I64(test, hostsim_quiesce(&fix_sim), HOSTSIM_RUNNING);
    CHECK(test, fix_answer_has(1, "present 0 verdict 00"));
    CHECK(test, hostsim_client_of(&fix_sim, 1)->closed_ms >= began + 4500);
    CHECK_EQ_U64(test, hostsim_idle_waits(&fix_sim), 0);
}

CTEST_SUITE("hostsim_listener",
            {"a_wait_with_nothing_to_watch_sleeps_the_timeout", t_a_wait_with_nothing_to_watch_sleeps_the_timeout},
            {"a_client_wakes_the_listener_at_its_arrival", t_a_client_wakes_the_listener_at_its_arrival},
            {"a_client_left_out_of_the_watch_does_not_wake_it", t_a_client_left_out_of_the_watch_does_not_wake_it},
            {"a_chunk_comes_due_at_its_time", t_a_chunk_comes_due_at_its_time},
            {"an_end_and_a_reset_reach_the_reader", t_an_end_and_a_reset_reach_the_reader},
            {"closing_the_listener_refuses_the_waiting_clients", t_closing_the_listener_refuses_the_waiting_clients},
            {"a_refused_client_is_never_accepted_again", t_a_refused_client_is_never_accepted_again},
            {"a_slow_client_is_served_without_a_spin", t_a_slow_client_is_served_without_a_spin})
