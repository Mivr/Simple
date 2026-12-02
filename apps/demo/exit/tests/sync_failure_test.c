#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "apps/demo/exit/tests/exit_crash.h"

enum { FAILING_STEP_GROUP = 3, RECORDS_APPEND = 2 * FAILING_STEP_GROUP + 1, COMMIT_APPEND = RECORDS_APPEND + 1 };

static exit_crash_findings findings;

static void expect_stopped_and_cut(ctest_t *test, const exit_failed_run *failed) {
    demo_load_ask ask = exit_ask_of(100, 1, 1);
    uint32_t size = 7;
    CHECK(test, !evhost_is_open(&exit_host));
    CHECK_EQ_I64(test, exit_push(&ask), EVHOST_NOT_OPEN);
    CHECK(test, evhost_state(&exit_host, DEMO_KIOSK, 0, &size) == NULL);
    CHECK_EQ_U64(test, exit_outlet.count, failed->delivered_before);
    CHECK_EQ_U64(test, failed->file_size, failed->synced_before);
    CHECK(test, exit_lock_free());
}

static void sync_failure_at(ctest_t *test, uint32_t append) {
    exit_failed_run failed;
    exit_reset();
    exit_tear_arm(append, (simfs_fault_t){SIMFS_FAULT_FSYNC_IO, 1}, (simfs_fault_t){SIMFS_FAULT_NONE, 0});
    CHECK_EQ_I64(test, exit_open_app(&demo_application, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, exit_push_all(exit_scenario, EXIT_ASKS), EXIT_ASKS);
    exit_run_to_failure(&failed);
    CHECK_EQ_I64(test, failed.result, EVHOST_IO);
    CHECK(test, exit_tearing.appends >= append);
    expect_stopped_and_cut(test, &failed);
    exit_second_process(&findings);
    CHECK(test, findings.repushed > 0);
    CHECK(test, exit_crash_sound(&findings));
}

static void t_sync_failure_stops_host_and_recovers(ctest_t *test) {
    sync_failure_at(test, RECORDS_APPEND);
    sync_failure_at(test, COMMIT_APPEND);
}

CTEST_SUITE("sync_failure", {"sync_failure_stops_host_and_recovers", t_sync_failure_stops_host_and_recovers})
