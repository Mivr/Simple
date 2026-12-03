#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/hostsim/tests/fixture.h"

enum { POINTS_MOST = 64, FETCH_TURNS_MOST = 2000 };

static bool serving(void) {
    return fix_init() && fix_start() == HOSTSIM_RUNNING && hostsim_quiesce(&fix_sim) == HOSTSIM_RUNNING;
}

static uint64_t data_steps(void) {
    return simfs_steps(&fix_sim.data_fs);
}

static uint64_t points_of_a_call(void) {
    uint64_t before;
    if (!serving()) return 0;
    before = data_steps();
    if (fix_call(hostsim_now(&fix_sim), NULL) == 0 || hostsim_quiesce(&fix_sim) != HOSTSIM_RUNNING) return 0;
    return data_steps() - before;
}

static uint32_t answers_in(core_str_t answer) {
    uint32_t found = 0;
    core_str_t mark = core_str_from_cstr("HTTP/1.1 ");
    while (answer.len > 0) {
        size_t offset = core_str_find(answer, mark);
        if (offset == CORE_NPOS) break;
        found++;
        answer = (core_str_t){answer.ptr + offset + mark.len, answer.len - offset - mark.len};
    }
    return found;
}

static int crash_at(uint64_t point, uint32_t *client) {
    simfs_fault_t fault = {.kind = SIMFS_FAULT_DIE, .arg = point};
    int code;
    if (!serving() || !hostsim_fault(&fix_sim, HOSTSIM_PLACE_DATA, &fault)) return ROOT_EXIT_FAILED;
    *client = fix_call(hostsim_now(&fix_sim), NULL);
    code = hostsim_quiesce(&fix_sim);
    if (code == HOSTSIM_CRASHED) code = fix_start();
    if (code == HOSTSIM_RUNNING) code = hostsim_quiesce(&fix_sim);
    return code;
}

static void check_point(ctest_t *test, uint64_t point) {
    uint32_t client = 0;
    core_str_t answer;
    CHECK_EQ_I64(test, crash_at(point, &client), HOSTSIM_RUNNING);
    answer = hostsim_answer_of(&fix_sim, client);
    CHECK(test, hostsim_settled(&fix_sim, client));
    CHECK(test, answers_in(answer) <= 1);
    CHECK(test, answer.len == 0 || fix_answer_has(client, "present 0 verdict 00"));
    CHECK(test, fix_book_of()->received <= 1);
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
    CHECK(test, fix_kinds_in_file(FIX_RECEIVED) <= 1);
    CHECK(test, fix_replays_same());
}

static void t_every_write_point_of_a_call_gives_one_answer_or_none(ctest_t *test) {
    uint64_t points = points_of_a_call();
    CHECK(test, points > 0 && points <= POINTS_MOST);
    for (uint64_t point = 1; point <= points && point <= POINTS_MOST; point++) check_point(test, point);
}

static void t_a_death_at_the_first_write_point_crashes_the_process(ctest_t *test) {
    simfs_fault_t fault = {.kind = SIMFS_FAULT_DIE, .arg = 1};
    uint32_t client;
    CHECK(test, serving());
    CHECK(test, hostsim_fault(&fix_sim, HOSTSIM_PLACE_DATA, &fault));
    client = fix_call(hostsim_now(&fix_sim), NULL);
    CHECK_EQ_I64(test, hostsim_quiesce(&fix_sim), HOSTSIM_CRASHED);
    CHECK(test, !hostsim_running(&fix_sim));
    CHECK(test, hostsim_client_of(&fix_sim, client)->dropped);
    CHECK_EQ_U64(test, hostsim_answer_of(&fix_sim, client).len, 0);
    CHECK_EQ_I64(test, fix_start(), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, fix_book_of()->starts, 2);
}

static bool turn_into_the_key_fetch(void) {
    for (uint32_t turns = 0; turns < FETCH_TURNS_MOST; turns++) {
        if (hostsim_turn(&fix_sim) != HOSTSIM_RUNNING) return false;
        if (fix_kinds_in_file(FIX_REQUEST) > 0) return true;
    }
    return false;
}

static void t_a_crash_inside_the_key_fetch_ends_it_unknown_and_fetches_again(ctest_t *test) {
    CHECK(test, fix_init());
    CHECK_EQ_U64(test, hostsim_serve_keys(&fix_sim), 1);
    CHECK_EQ_I64(test, fix_start(), HOSTSIM_RUNNING);
    CHECK(test, turn_into_the_key_fetch());
    CHECK_EQ_U64(test, fix_kinds_in_file(FIX_ANSWERED), 0);
    hostsim_crash(&fix_sim);
    CHECK_EQ_I64(test, fix_start(), HOSTSIM_RUNNING);
    CHECK_EQ_I64(test, hostsim_quiesce(&fix_sim), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, fix_book_of()->starts, 2);
    CHECK_EQ_U64(test, fix_pace()->in_flight, 0);
    CHECK_EQ_U64(test, fix_pace()->last_outcome, 0);
    CHECK_EQ_U64(test, fix_pace()->fetches, 99);
    CHECK_EQ_U64(test, fix_keys()->store.n_keys, 1);
}

CTEST_SUITE("hostsim_crash",
            {"every_write_point_of_a_call_gives_one_answer_or_none",
             t_every_write_point_of_a_call_gives_one_answer_or_none},
            {"a_death_at_the_first_write_point_crashes_the_process",
             t_a_death_at_the_first_write_point_crashes_the_process},
            {"a_crash_inside_the_key_fetch_ends_it_unknown_and_fetches_again",
             t_a_crash_inside_the_key_fetch_ends_it_unknown_and_fetches_again})
