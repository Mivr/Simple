#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"

enum { NARROW_STEPS = 8 };

static walk_kit_groups groups;

static uint64_t syncs_of_a_fresh_start(const root_config *config) {
    if (!club_sim_fresh(config)) return 0;
    return club_sim_syncs();
}

static uint64_t syncs_of_a_restart(void) {
    uint64_t before;
    if (!club_sim_stopped()) return 0;
    before = club_sim_syncs();
    if (!club_sim_again()) return 0;
    return club_sim_syncs() - before;
}

static void restart_groups(ctest_t *test, const root_config *config) {
    CHECK(test, club_sim_fresh(config));
    CHECK(test, club_sim_people(CLUB_SIM_PEOPLE));
    CHECK(test, club_sim_stopped());
    CHECK(test, club_sim_again());
    CHECK(test, club_sim_stopped());
    CHECK(test, club_sim_walk(&club_sim_walked));
    club_sim_groups(CLUB_SIM_RUN_STEPS, &groups);
}

static void t_the_loop_ticks_nothing_itself_only_the_clock_slot_does(ctest_t *test) {
    CHECK(test, club_sim_fresh(club_sim_root(0)));
    CHECK_EQ_U64(test, club_sim_host.memory.loop.config.tick_count, 0);
    CHECK(test, club_sim_host.memory.loop.drivers[ROOT_SLOT_CLOCK].self == &club_sim_host.memory.clock);
    CHECK_EQ_U64(test, club_sim_host.memory.clock.config.binding_count, 15);
}

static void t_the_club_groups_take_one_loop_run_of_64_steps(ctest_t *test) {
    CHECK_EQ_U64(test, club_host.group_steps, 64);
}

static void t_a_fresh_club_start_makes_82_syncs(ctest_t *test) {
    CHECK_EQ_U64(test, syncs_of_a_fresh_start(club_sim_root(0)), 82);
}

static void t_a_club_restart_makes_26_syncs(ctest_t *test) {
    CHECK(test, club_sim_fresh(club_sim_root(0)));
    CHECK_EQ_U64(test, syncs_of_a_restart(), 26);
}

static void t_with_8_steps_a_group_the_starts_made_236_and_28_syncs(ctest_t *test) {
    CHECK_EQ_U64(test, syncs_of_a_fresh_start(club_sim_root(NARROW_STEPS)), 236);
    CHECK_EQ_U64(test, syncs_of_a_restart(), 28);
}

static void t_a_restart_with_120_people_fills_its_groups_to_64_steps(ctest_t *test) {
    restart_groups(test, club_sim_root(0));
    CHECK_EQ_U64(test, groups.most_steps, 64);
    CHECK_EQ_U64(test, groups.over_bound, 0);
    CHECK_EQ_U64(test, groups.closed_short, 0);
}

static void t_with_8_steps_the_restart_with_120_people_closed_groups_short(ctest_t *test) {
    restart_groups(test, club_sim_root(NARROW_STEPS));
    CHECK_EQ_U64(test, groups.most_steps, 8);
    CHECK(test, groups.closed_short > 0);
}

static void t_a_restart_of_120_people_makes_24_syncs_54_with_8_steps(ctest_t *test) {
    CHECK(test, club_sim_fresh(club_sim_root(0)));
    CHECK(test, club_sim_people(CLUB_SIM_PEOPLE));
    CHECK_EQ_U64(test, syncs_of_a_restart(), 24);
    CHECK(test, club_sim_fresh(club_sim_root(NARROW_STEPS)));
    CHECK(test, club_sim_people(CLUB_SIM_PEOPLE));
    CHECK_EQ_U64(test, syncs_of_a_restart(), 54);
}

CTEST_SUITE("club_syncs",
            {"the_loop_ticks_nothing_itself_only_the_clock_slot_does", t_the_loop_ticks_nothing_itself_only_the_clock_slot_does},
            {"the_club_groups_take_one_loop_run_of_64_steps", t_the_club_groups_take_one_loop_run_of_64_steps},
            {"a_fresh_club_start_makes_82_syncs", t_a_fresh_club_start_makes_82_syncs},
            {"a_club_restart_makes_26_syncs", t_a_club_restart_makes_26_syncs},
            {"with_8_steps_a_group_the_starts_made_236_and_28_syncs",
             t_with_8_steps_a_group_the_starts_made_236_and_28_syncs},
            {"a_restart_with_120_people_fills_its_groups_to_64_steps",
             t_a_restart_with_120_people_fills_its_groups_to_64_steps},
            {"with_8_steps_the_restart_with_120_people_closed_groups_short",
             t_with_8_steps_the_restart_with_120_people_closed_groups_short},
            {"a_restart_of_120_people_makes_24_syncs_54_with_8_steps",
             t_a_restart_of_120_people_makes_24_syncs_54_with_8_steps})
