#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "apps/demo/exit/tests/exit_crash.h"

enum { FAILING_STEP_GROUP = 3, RECORDS_APPEND = 2 * FAILING_STEP_GROUP + 1, TORN_BYTES = 100 };

static exit_crash_findings findings;

static void t_failed_truncate_refuses_reopen(ctest_t *test) {
    exit_failed_run failed;
    evreplay_report report;
    uint64_t steps;
    exit_reset();
    exit_tear_arm(RECORDS_APPEND, (simfs_fault_t){SIMFS_FAULT_TORN_APPEND, TORN_BYTES},
                  (simfs_fault_t){SIMFS_FAULT_FSYNC_IO, 1});
    CHECK_EQ_I64(test, exit_open_app(&demo_application, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, exit_push_all(exit_scenario, EXIT_ASKS), EXIT_ASKS);
    exit_run_to_failure(&failed);
    CHECK_EQ_I64(test, failed.result, EVHOST_IO);
    CHECK(test, exit_guard.poisoned);
    CHECK_EQ_U64(test, failed.file_size, failed.synced_before + TORN_BYTES);
    steps = simfs_steps(&exit_fs);
    CHECK_EQ_I64(test, exit_open_app(&demo_application, NULL), EVHOST_POISONED);
    exit_process_died();
    CHECK_EQ_I64(test, exit_open_app(&demo_application, NULL), EVHOST_POISONED);
    CHECK_EQ_U64(test, simfs_steps(&exit_fs), steps);
    CHECK_EQ_I64(test, exit_replay(&demo_application, false, &report), EVREPLAY_SAME);
    CHECK_EQ_U64(test, report.torn_bytes, TORN_BYTES);
    CHECK_EQ_I64(test, rawfile_unpoison(simfs_port(&exit_fs), exit_file_name()), RAWFILE_OK);
    exit_process_died();
    exit_second_process(&findings);
    CHECK_EQ_U64(test, findings.torn_bytes, TORN_BYTES);
    CHECK(test, exit_crash_sound(&findings));
}

CTEST_SUITE("failed_truncate", {"failed_truncate_refuses_reopen", t_failed_truncate_refuses_reopen})
