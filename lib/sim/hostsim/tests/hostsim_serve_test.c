#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/hostsim/tests/fixture.h"

static void t_a_request_is_served_end_to_end(ctest_t *test) {
    uint32_t client;
    CHECK(test, fix_init());
    CHECK_EQ_I64(test, fix_start(), HOSTSIM_RUNNING);
    client = fix_call(hostsim_now(&fix_sim), NULL);
    CHECK(test, client != 0);
    CHECK_EQ_I64(test, hostsim_quiesce(&fix_sim), HOSTSIM_RUNNING);
    CHECK(test, hostsim_settled(&fix_sim, client));
    CHECK(test, fix_answer_has(client, "HTTP/1.1 200 X\r\n"));
    CHECK(test, fix_answer_has(client, "present 0 verdict 00 email "));
    CHECK_EQ_U64(test, fix_book_of()->received, 1);
    CHECK_EQ_U64(test, fix_book_of()->closed, 1);
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, fix_kinds_in_file(FIX_RECEIVED), 1);
    CHECK_EQ_U64(test, fix_kinds_in_file(FIX_SEND), 1);
    CHECK_EQ_U64(test, fix_kinds_in_file(FIX_CLOSED), 1);
    CHECK(test, fix_replays_same());
}

static void t_the_start_says_the_roots_serving_line(ctest_t *test) {
    CHECK(test, fix_init());
    CHECK_EQ_I64(test, fix_start(), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "serving http://127.0.0.1:8080/mcp, events replayed 0"), 1);
    CHECK(test, hostsim_running(&fix_sim));
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
    CHECK(test, !hostsim_running(&fix_sim));
    CHECK_EQ_I64(test, hostsim_start(&fix_sim), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "serving http://127.0.0.1:8080/mcp"), 2);
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
}

static void t_an_idle_server_does_not_spin(ctest_t *test) {
    uint32_t turns;
    uint64_t seconds;
    CHECK(test, fix_init());
    CHECK_EQ_I64(test, fix_start(), HOSTSIM_RUNNING);
    CHECK_EQ_I64(test, hostsim_quiesce(&fix_sim), HOSTSIM_RUNNING);
    turns = fix_sim.turns;
    seconds = fix_book_of()->seconds;
    CHECK_EQ_I64(test, hostsim_run_for(&fix_sim, 60000), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, hostsim_idle_waits(&fix_sim), 0);
    CHECK_EQ_U64(test, fix_book_of()->seconds - seconds, 60);
    CHECK(test, fix_sim.turns - turns <= 2u * 60u + 1u);
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
}

CTEST_SUITE("hostsim_serve", {"a_request_is_served_end_to_end", t_a_request_is_served_end_to_end},
            {"the_start_says_the_roots_serving_line", t_the_start_says_the_roots_serving_line},
            {"an_idle_server_does_not_spin", t_an_idle_server_does_not_spin})
