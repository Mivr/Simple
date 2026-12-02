#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "apps/demo/exit/tests/exit_convert.h"
#include "apps/demo/exit/tests/exit_crash.h"

enum { FILE_COPY_BYTES = 64 * 1024, CREATE_STEPS = 4 };

static exit_conv_placed placed;
static exit_states replayed;
static exit_states folded;
static unsigned char before[FILE_COPY_BYTES];
static unsigned char after[FILE_COPY_BYTES];

static void convert_two_groups(ctest_t *test) {
    desk_ask ask = {.request = 0, .counter = 1, .amount = 5, .label_bytes = 0};
    desk_answer answer = {.total = 5, .counter = 1, .request = 0, .outcome = DESK_OUTCOME_ADDED};
    counts_added added = {.ticket = 0, .total = 5, .counter = 1};
    CHECK_EQ_I64(test, exit_conv_create(), RAWFILE_OK);
    CHECK(test, exit_conv_put(&(exit_conv_record){DEMO_KIOSK, DESK_ASK, 0, 700, NULL, &ask, sizeof ask}, &placed));
    CHECK(test, exit_conv_put(&(exit_conv_record){DEMO_KIOSK, DESK_ANSWER, 1, 650, NULL, &answer, sizeof answer}, &placed));
    CHECK_EQ_I64(test, exit_conv_commit(), RAWFILE_OK);
    CHECK(test, exit_conv_put(&(exit_conv_record){DEMO_TALLY, COUNTS_ADDED, 0, 600, NULL, &added, sizeof added}, &placed));
    CHECK_EQ_I64(test, exit_conv_commit(), RAWFILE_OK);
    exit_conv_close();
}

static void open_is_refused_and_changes_nothing(ctest_t *test) {
    evhost_report report;
    uint64_t size_before = 0;
    uint64_t size_after = 0;
    uint64_t steps;
    CHECK(test, exit_file_read(before, sizeof before, &size_before));
    steps = simfs_steps(&exit_fs);
    CHECK_EQ_I64(test, exit_open_app(&demo_application, &report), EVHOST_LINKS);
    CHECK_EQ_I64(test, report.links, EVLINK_IMPORT);
    CHECK(test, exit_lock_free());
    CHECK_EQ_U64(test, simfs_steps(&exit_fs), steps);
    CHECK(test, exit_file_read(after, sizeof after, &size_after));
    CHECK_EQ_MEM(test, before, size_before, after, size_after);
}

static void replay_refuses_unless_fold_only(ctest_t *test) {
    evreplay_report report;
    CHECK_EQ_I64(test, exit_replay(&demo_application, false, &report), EVREPLAY_IMPORT);
    CHECK_EQ_I64(test, exit_replay(&demo_application, true, &report), EVREPLAY_SAME);
    CHECK(test, exit_replay_states(exit_replayed(), &replayed));
    exit_fold(exit_walk(), &folded);
    CHECK_EQ_U64(test, exit_states_differ(&replayed, &folded), 0);
    CHECK_EQ_U64(test, folded.totals.total[0], 5);
}

static void interrupted_creation(ctest_t *test, uint32_t *absent, uint32_t *refused) {
    for (uint64_t step = 1; step <= CREATE_STEPS; step++) {
        exit_reset();
        CHECK(test, simfs_fault(&exit_fs, &(simfs_fault_t){SIMFS_FAULT_DIE, step}));
        CHECK(test, exit_conv_create() != RAWFILE_OK);
        CHECK(test, simfs_revive(&exit_fs));
        exit_process_died();
        if (exit_file_size() == 0) {
            (*absent)++;
            continue;
        }
        CHECK_EQ_I64(test, exit_open_app(&demo_application, NULL), EVHOST_LINKS);
        (*refused)++;
    }
}

static void t_unfinished_import_is_refused(ctest_t *test) {
    uint32_t absent = 0;
    uint32_t refused = 0;
    exit_reset();
    convert_two_groups(test);
    open_is_refused_and_changes_nothing(test);
    replay_refuses_unless_fold_only(test);
    interrupted_creation(test, &absent, &refused);
    CHECK_EQ_U64(test, absent + refused, CREATE_STEPS);
    CHECK(test, absent > 0);
    CHECK(test, refused > 0);
}

CTEST_SUITE("unfinished_import", {"unfinished_import_is_refused", t_unfinished_import_is_refused})
