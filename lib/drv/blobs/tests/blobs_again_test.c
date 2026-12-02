#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/blobs/tests/fixture.h"

enum { PART = FIXTURE_PART_BYTES, STREAM = 6, SEED = 12, WRITE_PARTS = 1 };

static bool deliver_again(bool is_close, uint32_t index) {
    static fx_record record;
    record.system = INK;
    if (is_close) fx_close_record(&record, STREAM, index, (uint64_t)index * PART);
    else fx_part_record(&record, STREAM, index, PART);
    record.again = true;
    return fx_deliver(&record);
}

static void t_parts_and_closes_delivered_again_are_ignored(ctest_t *test) {
    uint64_t steps;
    fx_reset();
    CHECK(test, fx_start());
    steps = simfs_steps(&fx_blob_fs);
    CHECK(test, deliver_again(false, 0));
    CHECK(test, deliver_again(true, 1));
    CHECK_EQ_U64(test, simfs_steps(&fx_blob_fs), steps);
    CHECK(test, fx_part(INK, STREAM, 0, PART));
    CHECK(test, deliver_again(false, 1));
    CHECK(test, fx_part(INK, STREAM, 1, PART));
    CHECK(test, deliver_again(true, 2));
    CHECK_EQ_U64(test, fx_queued(INK), 0);
    CHECK_EQ_U64(test, fx_count_files().stagings, 1);
    CHECK(test, fx_close(INK, STREAM, 2, 2 * PART));
    CHECK_EQ_U64(test, fx_queued(INK), 1);
}

static void crash_before_the_answer_commits(ctest_t *test) {
    fx_reset();
    CHECK(test, fx_start());
    CHECK(test, fx_push_write(INK, STREAM, SEED, WRITE_PARTS));
    CHECK_EQ_U64(test, evhost_run(&fx_host, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, fx_outlets.delivered, WRITE_PARTS + 1);
    CHECK_EQ_U64(test, fx_queued(INK), 1);
    CHECK_EQ_U64(test, fx_count_files().finals, 1);
    CHECK(test, simfs_fault(&fx_event_fs, &(simfs_fault_t){SIMFS_FAULT_DIE, 1}));
    CHECK_EQ_U64(test, evhost_run(&fx_host, NULL), EVHOST_IO);
}

static void t_after_a_crash_the_owner_sees_not_stored_and_may_store_again(ctest_t *test) {
    uint64_t steps;
    crash_before_the_answer_commits(test);
    CHECK(test, fx_restart());
    CHECK_EQ_U64(test, fx_outlets.again, WRITE_PARTS + 1);
    CHECK_EQ_U64(test, fx_queued(INK), 0);
    CHECK_EQ_U64(test, fx_scribe[INK].writes, 1);
    CHECK_EQ_U64(test, fx_scribe[INK].ended_at_start, 1);
    CHECK_EQ_U64(test, fx_scribe[INK].waiting, 0);
    CHECK_EQ_U64(test, fx_scribe[INK].stored, 0);
    CHECK_EQ_U64(test, fx_count_files().stagings, 0);
    steps = simfs_steps(&fx_blob_fs);
    CHECK(test, fx_push_write(INK, STREAM + 1, SEED, WRITE_PARTS));
    CHECK(test, fx_run());
    CHECK_EQ_U64(test, fx_scribe[INK].answered, 1);
    CHECK_EQ_U64(test, fx_scribe[INK].last_stored.stream, STREAM + 1);
    CHECK_EQ_U64(test, fx_scribe[INK].last_seen.found, 1);
    CHECK_EQ_U64(test, fx_scribe[INK].last_seen.bytes, WRITE_PARTS * PART);
    CHECK_EQ_U64(test, fx_count_files().finals, 1);
    CHECK_EQ_U64(test, simfs_steps(&fx_blob_fs) - steps, 3 + 2);
}

static void t_a_second_restart_redelivers_nothing_the_owner_waits_for(ctest_t *test) {
    crash_before_the_answer_commits(test);
    CHECK(test, fx_restart());
    CHECK(test, fx_run());
    CHECK(test, fx_restart());
    CHECK_EQ_U64(test, fx_queued(INK), 0);
    CHECK_EQ_U64(test, fx_scribe[INK].ended_at_start, 1);
    CHECK_EQ_U64(test, fx_scribe[INK].stored, 0);
    CHECK_EQ_U64(test, fx_scribe[INK].starts, 3);
}

CTEST_SUITE("blobs_again",
            {"parts_and_closes_delivered_again_are_ignored", t_parts_and_closes_delivered_again_are_ignored},
            {"after_a_crash_the_owner_sees_not_stored_and_may_store_again",
             t_after_a_crash_the_owner_sees_not_stored_and_may_store_again},
            {"a_second_restart_redelivers_nothing_the_owner_waits_for",
             t_a_second_restart_redelivers_nothing_the_owner_waits_for})
