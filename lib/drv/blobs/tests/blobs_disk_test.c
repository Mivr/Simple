#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/blobs/tests/fixture.h"

enum { PART = FIXTURE_PART_BYTES, KEPT_STREAM = 1, STREAM = 2, NEXT_STREAM = 3, SEED = 8 };

typedef struct fault {
    simfs_fault_kind_t kind;
    uint64_t arg;
} fault;

static const fault replace_faults[] = {
    {SIMFS_FAULT_CRASH, 1}, {SIMFS_FAULT_FSYNC_IO, 1}, {SIMFS_FAULT_RENAME_IO, 1}, {SIMFS_FAULT_FSYNC_IO, 2},
    {SIMFS_FAULT_NO_SPACE, 0}};

static const fault append_faults[] = {
    {SIMFS_FAULT_CRASH, 1}, {SIMFS_FAULT_FSYNC_IO, 1}, {SIMFS_FAULT_TORN_APPEND, 5}, {SIMFS_FAULT_NO_SPACE, 0}};

static unsigned char kept[PART * 3];
static unsigned char kept_hash[IO_HASH_BYTES];

static void arm(fault armed) {
    ports_kfs_t files = simfs_port(&fx_blob_fs);
    uint64_t free_bytes = 0;
    if (armed.kind != SIMFS_FAULT_NO_SPACE) {
        fx_fault(armed.kind, armed.arg);
        return;
    }
    (void)files.ops->free_bytes(files.ctx, &free_bytes);
    fx_fault(SIMFS_FAULT_NO_SPACE, 6u * 1024u * 1024u - free_bytes);
}

static void start_with_a_kept_blob(ctest_t *test) {
    fx_reset();
    CHECK(test, fx_start());
    for (uint32_t index = 0; index < 3; index++) CHECK(test, fx_part(INK, KEPT_STREAM, index, PART));
    CHECK(test, fx_close(INK, KEPT_STREAM, 3, 3 * PART));
    CHECK(test, fx_run());
    fx_content(KEPT_STREAM, 0, sizeof kept, kept);
    fx_hash(kept, sizeof kept, kept_hash);
}

static void check_still_serving(ctest_t *test) {
    fx_census census = fx_count_files();
    CHECK_EQ_U64(test, fx_queued(INK), 0);
    CHECK_EQ_U64(test, census.finals, 1);
    CHECK_EQ_U64(test, census.stagings, 0);
    CHECK_EQ_U64(test, census.unsound, 0);
    CHECK(test, fx_reads_right(kept_hash, kept, sizeof kept));
    fx_fault(SIMFS_FAULT_NONE, 0);
    CHECK(test, fx_part(INK, NEXT_STREAM, 0, PART));
    CHECK(test, fx_close(INK, NEXT_STREAM, 1, PART));
    CHECK_EQ_U64(test, fx_queued(INK), 1);
    CHECK_EQ_U64(test, fx_count_files().finals, 2);
}

static void t_a_close_whose_write_fails_is_answered_disk(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof replace_faults / sizeof replace_faults[0]; index++) {
        start_with_a_kept_blob(test);
        CHECK(test, fx_part(INK, STREAM, 0, PART));
        CHECK(test, fx_part(INK, STREAM, 1, PART));
        arm(replace_faults[index]);
        CHECK(test, fx_close(INK, STREAM, 2, 2 * PART));
        CHECK(test, fx_answered_once(INK, IO_STORED_DISK, STREAM, 2 * PART));
        check_still_serving(test);
    }
}

static void t_a_part_whose_append_fails_ends_the_stream(ctest_t *test) {
    for (uint32_t first = 0; first < 2; first++) {
        for (uint32_t index = 0; index < sizeof append_faults / sizeof append_faults[0]; index++) {
            start_with_a_kept_blob(test);
            if (first == 0) CHECK(test, fx_part(INK, STREAM, 0, PART));
            arm(append_faults[index]);
            CHECK(test, fx_part(INK, STREAM, 1u - first, PART));
            fx_fault(SIMFS_FAULT_NONE, 0);
            CHECK(test, fx_part(INK, STREAM, 2u - first, PART));
            CHECK(test, fx_close(INK, STREAM, 3u - first, (3u - first) * PART));
            CHECK(test, fx_answered_once(INK, IO_STORED_DISK, STREAM, (1u - first) * PART));
            check_still_serving(test);
        }
    }
}

static void t_a_put_whose_write_fails_returns_false_and_answers_nothing(ctest_t *test) {
    unsigned char body[PART];
    blobs_put_request put = {.system = INK, .source = IO_SOURCE_DRIVER, .bytes = body, .len = PART};
    fx_content(SEED, 0, PART, body);
    for (uint32_t index = 0; index < sizeof replace_faults / sizeof replace_faults[0]; index++) {
        unsigned char hash[IO_HASH_BYTES] = {0};
        unsigned char untouched[IO_HASH_BYTES] = {0};
        start_with_a_kept_blob(test);
        arm(replace_faults[index]);
        CHECK(test, !blobs_put(&fx_store, &put, hash));
        CHECK_EQ_MEM(test, hash, IO_HASH_BYTES, untouched, IO_HASH_BYTES);
        check_still_serving(test);
    }
}

static void t_a_staging_file_left_by_a_failed_removal_goes_at_the_next_start(ctest_t *test) {
    unsigned char hash[IO_HASH_BYTES];
    unsigned char bytes[2 * PART];
    start_with_a_kept_blob(test);
    CHECK(test, fx_part(INK, STREAM, 0, PART));
    CHECK(test, fx_part(INK, STREAM, 1, PART));
    fx_fault(SIMFS_FAULT_FSYNC_IO, 3);
    CHECK(test, fx_close(INK, STREAM, 2, 2 * PART));
    CHECK_EQ_U64(test, fx_queued(INK), 1);
    CHECK_EQ_U64(test, fx_count_files().stagings, 1);
    fx_content(STREAM, 0, sizeof bytes, bytes);
    fx_hash(bytes, sizeof bytes, hash);
    CHECK(test, fx_reads_right(hash, bytes, sizeof bytes));
    CHECK(test, fx_restart());
    CHECK_EQ_U64(test, fx_count_files().stagings, 0);
    CHECK_EQ_U64(test, fx_count_files().finals, 2);
}

static void t_a_failed_staging_removal_at_the_first_part_opens_nothing(ctest_t *test) {
    start_with_a_kept_blob(test);
    CHECK(test, fx_write_file("part-0001-0000000000000002", kept, 5));
    fx_fault(SIMFS_FAULT_FSYNC_IO, 1);
    CHECK(test, fx_part(INK, STREAM, 0, PART));
    CHECK(test, fx_close(INK, STREAM, 1, PART));
    CHECK(test, fx_answered_once(INK, IO_STORED_DISK, STREAM, 0));
    CHECK_EQ_U64(test, fx_count_files().stagings, 1);
    CHECK(test, fx_part(INK, STREAM, 0, PART));
    CHECK(test, fx_close(INK, STREAM, 1, PART));
    CHECK_EQ_U64(test, fx_queued(INK), 1);
    CHECK_EQ_U64(test, fx_count_files().stagings, 0);
}

CTEST_SUITE("blobs_disk",
            {"a_close_whose_write_fails_is_answered_disk", t_a_close_whose_write_fails_is_answered_disk},
            {"a_part_whose_append_fails_ends_the_stream", t_a_part_whose_append_fails_ends_the_stream},
            {"a_put_whose_write_fails_returns_false_and_answers_nothing",
             t_a_put_whose_write_fails_returns_false_and_answers_nothing},
            {"a_staging_file_left_by_a_failed_removal_goes_at_the_next_start",
             t_a_staging_file_left_by_a_failed_removal_goes_at_the_next_start},
            {"a_failed_staging_removal_at_the_first_part_opens_nothing",
             t_a_failed_staging_removal_at_the_first_part_opens_nothing})
