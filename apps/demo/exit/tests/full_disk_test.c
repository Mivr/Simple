#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "apps/demo/exit/tests/exit_crash.h"

enum { FAILING_STEP_GROUP = 3, RECORDS_APPEND = 2 * FAILING_STEP_GROUP + 1, LARGER_LIMIT = 512 * 1024 };

static exit_crash_findings findings;

static void t_full_disk_stops_host_and_recovers(ctest_t *test) {
    exit_failed_run failed;
    demo_load_ask ask = exit_ask_of(100, 1, 1);
    uint32_t size = 7;
    exit_reset();
    exit_tear_arm(RECORDS_APPEND, (simfs_fault_t){SIMFS_FAULT_NO_SPACE, 0}, (simfs_fault_t){SIMFS_FAULT_NONE, 0});
    CHECK_EQ_I64(test, exit_open_app(&demo_application, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, exit_push_all(exit_scenario, EXIT_ASKS), EXIT_ASKS);
    exit_run_to_failure(&failed);
    CHECK_EQ_I64(test, failed.result, EVHOST_NO_SPACE);
    CHECK(test, !evhost_is_open(&exit_host));
    CHECK_EQ_I64(test, exit_push(&ask), EVHOST_NOT_OPEN);
    CHECK(test, evhost_state(&exit_host, DEMO_KIOSK, 0, &size) == NULL);
    CHECK_EQ_U64(test, exit_outlet.count, failed.delivered_before);
    CHECK_EQ_U64(test, failed.file_size, failed.synced_before);
    CHECK(test, simfs_fault(&exit_fs, &(simfs_fault_t){SIMFS_FAULT_NO_SPACE, failed.file_size + LARGER_LIMIT}));
    exit_second_process(&findings);
    CHECK(test, findings.repushed > 0);
    CHECK(test, exit_crash_sound(&findings));
}

CTEST_SUITE("full_disk", {"full_disk_stops_host_and_recovers", t_full_disk_stops_host_and_recovers})
