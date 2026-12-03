#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/blobs/tests/crash_kit.h"

enum { STREAM_STEPS = 3 + 2 + 2 + 4 + 2, PUT_STEPS = 4, REMOVE_STEPS = 2, REPLACE_STEPS = 4, REPLACE_FSYNCS = 2 };

static uint64_t clean_steps(ctest_t *test, bool by_parts) {
    uint64_t before;
    CHECK(test, crash_prepare());
    before = simfs_steps(&fx_blob_fs);
    if (by_parts) {
        crash_parts(0);
        crash_close();
    } else {
        CHECK(test, crash_put());
    }
    CHECK_EQ_U64(test, fx_queued(INK), 1);
    return simfs_steps(&fx_blob_fs) - before;
}

static void crash_stream_at(ctest_t *test, uint64_t point, uint64_t answered_after) {
    bool stored = point > answered_after;
    CHECK(test, crash_prepare());
    fx_fault(SIMFS_FAULT_DIE, point);
    crash_parts(0);
    crash_close();
    CHECK(test, fx_one_answer(INK, stored ? IO_STORED_OK : IO_STORED_DISK));
    CHECK(test, crash_recovered(stored, false));
}

static void crash_put_at(ctest_t *test, uint64_t point, uint64_t answered_after) {
    bool pushed;
    bool kept;
    CHECK(test, crash_prepare());
    fx_fault(SIMFS_FAULT_DIE, point);
    kept = crash_put();
    pushed = fx_queued(INK) > 0;
    CHECK(test, pushed == kept);
    CHECK(test, pushed == (point > answered_after));
    CHECK(test, crash_recovered(false, pushed));
}

static void t_a_crash_at_every_step_of_a_stream_leaves_only_sound_files(ctest_t *test) {
    uint64_t total = clean_steps(test, true);
    CHECK_EQ_U64(test, total, STREAM_STEPS);
    for (uint64_t point = 1; point <= total + 1u; point++) crash_stream_at(test, point, total - REMOVE_STEPS);
}

static void t_a_crash_at_every_step_of_a_put_leaves_only_sound_files(ctest_t *test) {
    uint64_t total = clean_steps(test, false);
    CHECK_EQ_U64(test, total, PUT_STEPS);
    for (uint64_t point = 1; point <= total + 1u; point++) crash_put_at(test, point, total);
}

static void t_the_answer_to_a_stream_follows_the_directory_sync(ctest_t *test) {
    uint64_t steps;
    uint64_t fsyncs;
    CHECK(test, crash_prepare());
    crash_parts(0);
    steps = simfs_steps(&fx_blob_fs);
    fsyncs = simfs_fsyncs(&fx_blob_fs);
    fx_staging_removed.queued = 0;
    crash_close();
    CHECK_EQ_U64(test, fx_staging_removed.queued, 1);
    CHECK_EQ_U64(test, fx_staging_removed.steps - steps, REPLACE_STEPS);
    CHECK_EQ_U64(test, fx_staging_removed.fsyncs - fsyncs, REPLACE_FSYNCS);
    CHECK(test, crash_stream_durable());
}

static void t_the_answer_to_a_put_follows_the_directory_sync(ctest_t *test) {
    uint64_t steps;
    uint64_t fsyncs;
    CHECK(test, crash_prepare());
    steps = simfs_steps(&fx_blob_fs);
    fsyncs = simfs_fsyncs(&fx_blob_fs);
    CHECK(test, crash_put());
    CHECK_EQ_U64(test, fx_queued(INK), 1);
    CHECK_EQ_U64(test, simfs_steps(&fx_blob_fs) - steps, REPLACE_STEPS);
    CHECK_EQ_U64(test, simfs_fsyncs(&fx_blob_fs) - fsyncs, REPLACE_FSYNCS);
    CHECK(test, crash_body_durable());
}

CTEST_SUITE("blobs_crash",
            {"a_crash_at_every_step_of_a_stream_leaves_only_sound_files",
             t_a_crash_at_every_step_of_a_stream_leaves_only_sound_files},
            {"a_crash_at_every_step_of_a_put_leaves_only_sound_files",
             t_a_crash_at_every_step_of_a_put_leaves_only_sound_files},
            {"the_answer_to_a_stream_follows_the_directory_sync", t_the_answer_to_a_stream_follows_the_directory_sync},
            {"the_answer_to_a_put_follows_the_directory_sync", t_the_answer_to_a_put_follows_the_directory_sync})
