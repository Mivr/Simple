#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"

enum { FIRST_CALLS = 4, NO_PERSON = 0, DECLARING_MS = 10000 };

static const char *const additions[FIRST_CALLS] = {
    "\"action\":\"add\",\"name\":\"Arrival One\",\"email\":\"arrival1@example.org\"",
    "\"action\":\"add\",\"name\":\"Arrival Two\",\"email\":\"arrival2@example.org\"",
    "\"action\":\"add\",\"name\":\"Arrival Three\",\"email\":\"arrival3@example.org\"",
    "\"action\":\"add\",\"name\":\"Arrival Four\",\"email\":\"arrival4@example.org\"",
};

static const char person_word[] = "person ";

static root_config chosen;

static bool is_digit(char letter) {
    return letter >= '0' && letter <= '9';
}

static uint64_t person_in(core_str_t answer) {
    uint64_t number = NO_PERSON;
    size_t word = sizeof person_word - 1u;
    for (size_t at = 0; at + word < answer.len; at++) {
        if (memcmp(answer.ptr + at, person_word, word) != 0) continue;
        for (size_t digit = at + word; digit < answer.len && is_digit(answer.ptr[digit]); digit++) {
            number = number * 10u + (uint64_t)(answer.ptr[digit] - '0');
        }
        return number;
    }
    return NO_PERSON;
}

static bool first_calls_in_order(drvclock_mode mode) {
    uint32_t clients[FIRST_CALLS];
    uint64_t earlier = NO_PERSON;
    chosen = *club_sim_root(0);
    chosen.clock_mode = (uint8_t)mode;
    if (!club_sim_fresh(&chosen) || hostsim_settle(&club_sim_host) != HOSTSIM_RUNNING) return false;
    if (mode == DRVCLOCK_DENSE && hostsim_run_for(&club_sim_host, DECLARING_MS) != HOSTSIM_RUNNING) return false;
    for (uint32_t index = 0; index < FIRST_CALLS; index++) {
        clients[index] = club_sim_tool("people", additions[index]);
        if (clients[index] == 0) return false;
    }
    if (hostsim_settle(&club_sim_host) != HOSTSIM_RUNNING) return false;
    for (uint32_t index = 0; index < FIRST_CALLS; index++) {
        uint64_t person = person_in(hostsim_answer_of(&club_sim_host, clients[index]));
        if (person == NO_PERSON || person <= earlier) return false;
        earlier = person;
    }
    return true;
}

static void t_four_first_calls_in_arrival_order_asked(ctest_t *test) {
    CHECK(test, first_calls_in_order(DRVCLOCK_ASKED));
}

static void t_four_first_calls_in_arrival_order_dense(ctest_t *test) {
    CHECK(test, first_calls_in_order(DRVCLOCK_DENSE));
}

CTEST_SUITE("club_first_calls",
            {"four_first_calls_get_ids_in_arrival_order_asked", t_four_first_calls_in_arrival_order_asked},
            {"four_first_calls_get_ids_in_arrival_order_dense", t_four_first_calls_in_arrival_order_dense})
