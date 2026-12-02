#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "apps/demo/exit/tests/exit_crash.h"

enum { FILE_COPY_BYTES = 256 * 1024 };

static unsigned char before[FILE_COPY_BYTES];
static unsigned char after[FILE_COPY_BYTES];

static void t_second_writer_is_refused(ctest_t *test) {
    evhost_config config = exit_second_config(&demo_application);
    uint64_t size_before = 0;
    uint64_t size_after = 0;
    uint64_t steps;
    CHECK_EQ_I64(test, exit_clean_run(), EVHOST_IDLE);
    CHECK(test, exit_file_read(before, sizeof before, &size_before));
    steps = simfs_steps(&exit_fs);
    CHECK_EQ_I64(test, evhost_open(&exit_second, &config, NULL), EVHOST_LOCKED);
    CHECK(test, !evhost_is_open(&exit_second));
    CHECK(test, evhost_is_open(&exit_host));
    CHECK_EQ_U64(test, simfs_steps(&exit_fs), steps);
    CHECK(test, exit_file_read(after, sizeof after, &size_after));
    CHECK_EQ_MEM(test, before, size_before, after, size_after);
    evhost_close(&exit_host);
    CHECK_EQ_I64(test, evhost_open(&exit_second, &config, NULL), EVHOST_OK);
    evhost_close(&exit_second);
}

CTEST_SUITE("second_writer", {"second_writer_is_refused", t_second_writer_is_refused})
