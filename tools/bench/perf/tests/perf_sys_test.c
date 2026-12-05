#include <stdio.h>
#include <stdlib.h>

#include "ctest/ctest.h"
#include "tools/bench/perf/perf.h"

enum { PATH_BYTES = 512, SOME_BYTES = 24 };

static char path_room[PATH_BYTES];
static posix_fs_t directory;
static perf_counts counts;

static const char *scratch_directory(void) {
    const char *base = getenv("TMPDIR");
    int written = snprintf(path_room, sizeof path_room, "%s/perf_sys_test", base == NULL ? "." : base);
    return written < 0 || written >= PATH_BYTES ? "." : path_room;
}

static ports_kfs_t opened(void) {
    counts = (perf_counts){0, 0, 0};
    if (posix_fs_open(&directory, perf_sys_counting(), &counts, scratch_directory(), 0700) != PORTS_KFS_OK) {
        return (ports_kfs_t){NULL, NULL};
    }
    return posix_fs_port(&directory);
}

static void t_counts_every_sync_and_every_written_byte(ctest_t *test) {
    static const unsigned char bytes[SOME_BYTES] = {1, 2, 3};
    ports_kfs_t files = opened();
    core_str_t name = core_str_from_cstr("counted");
    perf_counts seen;
    CHECK(test, files.ops != NULL);
    if (files.ops == NULL) {
        return;
    }
    (void)files.ops->remove(files.ctx, name);
    counts = (perf_counts){0, 0, 0};
    CHECK_EQ_I64(test, files.ops->append_sync(files.ctx, name, bytes, SOME_BYTES), PORTS_KFS_OK);
    CHECK_EQ_I64(test, files.ops->append_sync(files.ctx, name, bytes, SOME_BYTES), PORTS_KFS_OK);
    seen = perf_sys_read(&counts);
    CHECK(test, seen.fsyncs >= 2u);
    CHECK_EQ_U64(test, seen.written, 2u * SOME_BYTES);
    CHECK(test, seen.writes >= 2u);
    (void)files.ops->remove(files.ctx, name);
    posix_fs_close(&directory);
}

static void t_a_replace_is_counted_with_its_syncs(ctest_t *test) {
    static const unsigned char bytes[SOME_BYTES] = {4, 5, 6};
    ports_kfs_t files = opened();
    core_str_t name = core_str_from_cstr("replaced");
    CHECK(test, files.ops != NULL);
    if (files.ops == NULL) {
        return;
    }
    counts = (perf_counts){0, 0, 0};
    CHECK_EQ_I64(test, files.ops->replace(files.ctx, name, bytes, SOME_BYTES, 0600), PORTS_KFS_OK);
    CHECK(test, perf_sys_read(&counts).fsyncs >= 2u);
    CHECK_EQ_U64(test, perf_sys_read(&counts).written, SOME_BYTES);
    (void)files.ops->remove(files.ctx, name);
    posix_fs_close(&directory);
}

static void t_no_counter_reads_zero(ctest_t *test) {
    perf_counts seen = perf_sys_read(NULL);
    CHECK_EQ_U64(test, seen.fsyncs, 0);
    CHECK_EQ_U64(test, seen.writes, 0);
    CHECK_EQ_U64(test, seen.written, 0);
}

CTEST_SUITE("perf_sys",
            {"counts_every_sync_and_every_written_byte", t_counts_every_sync_and_every_written_byte},
            {"a_replace_is_counted_with_its_syncs", t_a_replace_is_counted_with_its_syncs},
            {"no_counter_reads_zero", t_no_counter_reads_zero})
