#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "apps/demo/exit/tests/exit_crash.h"

enum { BETWEEN_MARKS = (EXIT_STEP_MARK + EXIT_PUSH_MARK) / 2, LARGE_LIMIT = 1024 * 1024, FIRST_GROUPS = 2 };

static exit_crash_findings findings;

static bool arm_space_left(uint64_t left) {
    return simfs_fault(&exit_fs, &(simfs_fault_t){SIMFS_FAULT_NO_SPACE, exit_file_size() + left});
}

static uint32_t routed_pending(void) {
    exit_link_check links;
    exit_check_links(exit_walk(), &demo_application, &links);
    return links.pending;
}

static void fill_and_refuse_the_65th(ctest_t *test) {
    demo_load_ask extra = exit_ask_of(EXIT_STAND_IN_BASE, 1, 1);
    exit_reset();
    CHECK_EQ_I64(test, exit_open_app(&demo_application, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, exit_push_all(exit_scenario, EXIT_ASKS), EXIT_ASKS);
    CHECK_EQ_I64(test, exit_push(&extra), EVHOST_FULL);
    for (uint32_t group = 0; group < FIRST_GROUPS; group++) CHECK_EQ_I64(test, evhost_run(&exit_host, NULL), EVHOST_OK);
}

static void pushes_refused_between_the_marks(ctest_t *test) {
    demo_load_ask extra = exit_ask_of(EXIT_STAND_IN_BASE, 1, 1);
    uint32_t ran = 0;
    CHECK(test, arm_space_left(BETWEEN_MARKS));
    for (uint32_t group = 0; group < 3u; group++) {
        ran += evhost_run(&exit_host, NULL) == EVHOST_OK;
        CHECK_EQ_I64(test, exit_push(&extra), EVHOST_FULL);
    }
    CHECK_EQ_U64(test, ran, 3);
    CHECK(test, evinbox_count(&exit_host.inboxes[DEMO_KIOSK]) > 0);
}

static void runs_refused_below_the_step_mark(ctest_t *test) {
    uint64_t steps;
    uint64_t size;
    CHECK(test, arm_space_left(EXIT_STEP_MARK - 1u));
    steps = simfs_steps(&exit_fs);
    size = exit_file_size();
    CHECK(test, evinbox_count(&exit_host.inboxes[DEMO_KIOSK]) > 0);
    CHECK(test, routed_pending() > 0);
    CHECK_EQ_I64(test, evhost_run(&exit_host, NULL), EVHOST_LOW_SPACE);
    CHECK_EQ_I64(test, evhost_run(&exit_host, NULL), EVHOST_LOW_SPACE);
    CHECK(test, evhost_is_open(&exit_host));
    CHECK_EQ_U64(test, simfs_steps(&exit_fs), steps);
    CHECK_EQ_U64(test, exit_file_size(), size);
}

static void t_free_space_marks_hold(ctest_t *test) {
    evhost_report report;
    fill_and_refuse_the_65th(test);
    pushes_refused_between_the_marks(test);
    runs_refused_below_the_step_mark(test);
    evhost_close(&exit_host);
    CHECK_EQ_I64(test, exit_open_app(&demo_application, &report), EVHOST_OK);
    CHECK(test, report.free_bytes < EXIT_STEP_MARK);
    CHECK_EQ_I64(test, evhost_run(&exit_host, NULL), EVHOST_LOW_SPACE);
    evhost_close(&exit_host);
    CHECK(test, arm_space_left(LARGE_LIMIT));
    exit_second_process(&findings);
    CHECK(test, findings.repushed > 0);
    CHECK(test, exit_crash_sound(&findings));
}

CTEST_SUITE("free_space", {"free_space_marks_hold", t_free_space_marks_hold})
