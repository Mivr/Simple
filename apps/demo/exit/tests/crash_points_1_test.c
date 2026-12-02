#include <stdbool.h>
#include <stdint.h>

#include "apps/demo/exit/tests/crash_steps.h"

enum { FILE_COPY_BYTES = 256 * 1024 };

static exit_crash_findings found;
static unsigned char file_copy[FILE_COPY_BYTES];

static void t_crash_at_every_write_point_recovers(ctest_t *test) {
    crash_points(test, 0u, 2u);
}

static uint64_t last_group_start(uint32_t count) {
    for (uint32_t index = count; index > 0; index--) {
        const exit_record *record = &exit_records[index - 1u];
        if (record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED) return record->group;
    }
    return 0;
}

static void t_crash_check_lost_acknowledged_group_is_caught(ctest_t *test) {
    uint64_t size = 0;
    uint64_t cut;
    exit_reset();
    exit_first_process();
    cut = last_group_start(exit_walk());
    CHECK(test, cut > RAWFILE_HEADER_BYTES);
    CHECK(test, exit_file_read(file_copy, sizeof file_copy, &size));
    CHECK(test, cut < size);
    CHECK(test, exit_file_write(file_copy, cut));
    exit_process_died();
    exit_second_process(&found);
    CHECK(test, found.reopened);
    CHECK(test, found.deliveries.missing > 0);
    CHECK(test, !exit_crash_sound(&found));
}

CTEST_SUITE("crash_points_1", {"crash_at_every_write_point_recovers", t_crash_at_every_write_point_recovers},
            {"crash_check_lost_acknowledged_group_is_caught", t_crash_check_lost_acknowledged_group_is_caught})
