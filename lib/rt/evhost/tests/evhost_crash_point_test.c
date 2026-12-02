#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/crash.h"

static crash_findings findings;

static void expect_sound(ctest_t *test) {
    CHECK(test, findings.reopened);
    CHECK(test, findings.states_match);
    CHECK_EQ_U64(test, findings.unsynced, 0);
    CHECK_EQ_U64(test, findings.missing, 0);
    CHECK_EQ_U64(test, findings.undelivered, 0);
    CHECK_EQ_U64(test, findings.doubled, 0);
    CHECK_EQ_U64(test, findings.effects_doubled, 0);
    CHECK_EQ_U64(test, findings.links_wrong, 0);
    CHECK_EQ_U64(test, findings.unknown_early, 0);
    CHECK_EQ_U64(test, findings.unknown_twice, 0);
}

static void t_crash_point_at_every_step_then_the_same_process_goes_on(ctest_t *test) {
    uint64_t steps = crash_scenario_steps();
    for (uint64_t step = 1; step <= steps; step++) {
        kit_reset();
        CHECK(test, simfs_fault(&kit_fs, &(simfs_fault_t){SIMFS_FAULT_CRASH, step}));
        crash_first_process();
        kit_process_died();
        crash_second_process(&findings);
        expect_sound(test);
    }
}

static void t_crash_sync_failure_at_every_fsync_then_reopen(ctest_t *test) {
    uint64_t fsyncs;
    kit_reset();
    crash_first_process();
    fsyncs = simfs_fsyncs(&kit_fs);
    for (uint64_t fsync = 1; fsync <= fsyncs; fsync++) {
        kit_reset();
        CHECK(test, simfs_fault(&kit_fs, &(simfs_fault_t){SIMFS_FAULT_FSYNC_IO, fsync}));
        crash_first_process();
        kit_process_died();
        crash_second_process(&findings);
        expect_sound(test);
    }
}

CTEST_SUITE("evhost_crash_point",
            {"crash_point_at_every_step_then_the_same_process_goes_on",
             t_crash_point_at_every_step_then_the_same_process_goes_on},
            {"crash_sync_failure_at_every_fsync_then_reopen", t_crash_sync_failure_at_every_fsync_then_reopen})
