#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"

enum { FRONT_NUMBER = CLUB_FRONT + 1, PART = 12, SLICE = 24, LEAST_POINTS = 25 };

static void sweep(ctest_t *test, bool restart, uint64_t first, uint64_t last) {
    uint64_t points = club_sim_clean_points(restart);
    CHECK(test, points >= LEAST_POINTS);
    for (uint64_t point = first; point <= last && point <= points; point++) {
        CHECK(test, club_sim_until(restart, point));
        CHECK_EQ_U64(test, club_sim_crash_left(FRONT_NUMBER, MCP_OUTCALL_REQUEST), CLUB_SIM_SOUND);
    }
}

static void t_a_crash_early_in_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, 1, PART);
}

static void t_a_crash_midway_in_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, PART + 1u, 2u * PART);
}

static void t_a_crash_at_points_25_to_36_of_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, 25, 36);
}

static void t_a_crash_at_points_37_to_48_of_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, 37, 48);
}

static void t_a_crash_at_points_49_to_60_of_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, 49, 60);
}

static void t_a_crash_at_points_61_to_72_of_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, 61, 72);
}

static void t_a_crash_late_in_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, 2u * PART + 2u * SLICE + 1u, UINT64_MAX);
}

static void t_a_crash_early_in_a_restart_recovers_a_prefix(ctest_t *test) {
    sweep(test, true, 1, PART);
}

static void t_a_crash_at_points_13_to_24_of_a_restart_recovers_a_prefix(ctest_t *test) {
    sweep(test, true, 13, 24);
}

static void t_a_crash_at_points_25_to_36_of_a_restart_recovers_a_prefix(ctest_t *test) {
    sweep(test, true, 25, 36);
}

static void t_a_crash_at_points_37_to_48_of_a_restart_recovers_a_prefix(ctest_t *test) {
    sweep(test, true, 37, 48);
}

static void t_a_crash_at_points_49_to_60_of_a_restart_recovers_a_prefix(ctest_t *test) {
    sweep(test, true, 49, 60);
}

static void t_a_crash_late_in_a_restart_recovers_a_prefix(ctest_t *test) {
    sweep(test, true, PART + 2u * SLICE + 1u, UINT64_MAX);
}

static void t_a_fresh_start_has_84_crash_points_and_a_restart_64(ctest_t *test) {
    CHECK_EQ_U64(test, club_sim_clean_points(false), 84);
    CHECK_EQ_U64(test, club_sim_clean_points(true), 64);
}

static void t_a_file_recovered_from_a_crashed_start_replays_the_same(ctest_t *test) {
    CHECK(test, club_sim_clean_points(false) >= LEAST_POINTS);
    CHECK(test, club_sim_until(false, PART));
    CHECK_EQ_U64(test, club_sim_crash_left(FRONT_NUMBER, MCP_OUTCALL_REQUEST), CLUB_SIM_SOUND);
    CHECK(test, club_sim_replays_same());
}

CTEST_SUITE("club_crash_start",
            {"a_crash_early_in_a_fresh_start_recovers_a_prefix", t_a_crash_early_in_a_fresh_start_recovers_a_prefix},
            {"a_crash_midway_in_a_fresh_start_recovers_a_prefix", t_a_crash_midway_in_a_fresh_start_recovers_a_prefix},
            {"a_fresh_start_has_84_crash_points_and_a_restart_64", t_a_fresh_start_has_84_crash_points_and_a_restart_64},
            {"a_crash_at_points_25_to_36_of_a_fresh_start_recovers_a_prefix",
             t_a_crash_at_points_25_to_36_of_a_fresh_start_recovers_a_prefix},
            {"a_crash_at_points_37_to_48_of_a_fresh_start_recovers_a_prefix",
             t_a_crash_at_points_37_to_48_of_a_fresh_start_recovers_a_prefix},
            {"a_crash_at_points_49_to_60_of_a_fresh_start_recovers_a_prefix",
             t_a_crash_at_points_49_to_60_of_a_fresh_start_recovers_a_prefix},
            {"a_crash_at_points_61_to_72_of_a_fresh_start_recovers_a_prefix",
             t_a_crash_at_points_61_to_72_of_a_fresh_start_recovers_a_prefix},
            {"a_crash_late_in_a_fresh_start_recovers_a_prefix", t_a_crash_late_in_a_fresh_start_recovers_a_prefix},
            {"a_crash_early_in_a_restart_recovers_a_prefix", t_a_crash_early_in_a_restart_recovers_a_prefix},
            {"a_crash_at_points_13_to_24_of_a_restart_recovers_a_prefix",
             t_a_crash_at_points_13_to_24_of_a_restart_recovers_a_prefix},
            {"a_crash_at_points_25_to_36_of_a_restart_recovers_a_prefix",
             t_a_crash_at_points_25_to_36_of_a_restart_recovers_a_prefix},
            {"a_crash_at_points_37_to_48_of_a_restart_recovers_a_prefix",
             t_a_crash_at_points_37_to_48_of_a_restart_recovers_a_prefix},
            {"a_crash_at_points_49_to_60_of_a_restart_recovers_a_prefix",
             t_a_crash_at_points_49_to_60_of_a_restart_recovers_a_prefix},
            {"a_crash_late_in_a_restart_recovers_a_prefix", t_a_crash_late_in_a_restart_recovers_a_prefix},
            {"a_file_recovered_from_a_crashed_start_replays_the_same",
             t_a_file_recovered_from_a_crashed_start_replays_the_same})
