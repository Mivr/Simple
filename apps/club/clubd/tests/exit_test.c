#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/clubd/tests/kit.h"
#include "ctest/ctest.h"

enum { FAULT_AFTER = 1, RUN_MS = 5000 };

static const char LIST_ARGUMENTS[] = "\"action\":\"list\"";

static void call_now(void) {
    (void)clubd_kit_tool(hostsim_now(&clubd_kit_sim), "people", LIST_ARGUMENTS);
}

static void t_a_signal_exits_0_and_replays_the_same(ctest_t *test) {
    evreplay_report report;
    memset(&report, 0, sizeof report);
    CHECK(test, clubd_kit_serving());
    CHECK_EQ_I64(test, hostsim_stop(&clubd_kit_sim), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, kit_said("dropped"), 0);
    CHECK_EQ_I64(test, hostsim_replay(&clubd_kit_sim, &report), EVREPLAY_SAME);
}

static void t_a_failed_append_exits_3_and_says_why(ctest_t *test) {
    simfs_fault_t fault = {.kind = SIMFS_FAULT_FSYNC_IO, .arg = FAULT_AFTER};
    CHECK(test, clubd_kit_serving());
    CHECK(test, club_disk_fault(&fault));
    call_now();
    CHECK_EQ_I64(test, hostsim_run_for(&clubd_kit_sim, RUN_MS), ROOT_EXIT_HOST);
    CHECK(test, kit_said_error("clubd: appending to the event log failed; stopping so that a restart replays the log"));
    CHECK_EQ_U64(test, kit_said("dropped"), 0);
}

static void t_a_restart_after_exit_3_serves_again(ctest_t *test) {
    simfs_fault_t fault = {.kind = SIMFS_FAULT_FSYNC_IO, .arg = FAULT_AFTER};
    CHECK(test, clubd_kit_serving());
    CHECK(test, club_disk_fault(&fault));
    call_now();
    CHECK_EQ_I64(test, hostsim_run_for(&clubd_kit_sim, RUN_MS), ROOT_EXIT_HOST);
    CHECK_EQ_I64(test, hostsim_start(&clubd_kit_sim), HOSTSIM_RUNNING);
    CHECK(test, clubd_kit_quiet());
    CHECK_EQ_I64(test, hostsim_stop(&clubd_kit_sim), ROOT_EXIT_OK);
}

static void t_low_space_is_said_and_recovery_is_said(ctest_t *test) {
    CHECK(test, clubd_kit_serving());
    club_disk_room(clubd_kit_sim.memory.push_mark - 1u);
    call_now();
    CHECK_EQ_I64(test, hostsim_run_for(&clubd_kit_sim, RUN_MS), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, kit_said("clubd: low disk space: "), 1);
    club_disk_room_back();
    call_now();
    CHECK(test, clubd_kit_quiet());
    CHECK_EQ_U64(test, kit_said("clubd: disk space recovered"), 1);
    CHECK_EQ_I64(test, hostsim_stop(&clubd_kit_sim), ROOT_EXIT_OK);
}

CTEST_SUITE("clubd_exit",
            {"a_signal_exits_0_and_replays_the_same", t_a_signal_exits_0_and_replays_the_same},
            {"a_failed_append_exits_3_and_says_why", t_a_failed_append_exits_3_and_says_why},
            {"a_restart_after_exit_3_serves_again", t_a_restart_after_exit_3_serves_again},
            {"low_space_is_said_and_recovery_is_said", t_low_space_is_said_and_recovery_is_said})
