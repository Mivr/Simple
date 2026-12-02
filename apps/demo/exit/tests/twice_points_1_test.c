#include <stdbool.h>
#include <stdint.h>

#include "apps/demo/exit/tests/crash_steps.h"
#include "apps/demo/exit/tests/twice_steps.h"

enum { FILE_COPY_BYTES = 256 * 1024, MIDDLE_FIRST = 60 };

static exit_twice_findings found;
static unsigned char file_copy[FILE_COPY_BYTES];

static void t_crash_twice_at_every_pair_recovers(ctest_t *test) {
    twice_points(test, 0u, 18u);
}

static uint64_t last_step_group_start(uint32_t count) {
    for (uint32_t index = count; index > 0; index--) {
        const exit_record *record = &exit_records[index - 1u];
        if (record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED) return record->group;
    }
    return 0;
}

static void t_crash_twice_check_lost_group_of_the_middle_process_is_caught(ctest_t *test) {
    uint64_t size = 0;
    uint64_t cut;
    exit_reset();
    CHECK(test, simfs_fault(&exit_fs, &(simfs_fault_t){SIMFS_FAULT_DIE, MIDDLE_FIRST}));
    exit_first_process();
    CHECK(test, simfs_revive(&exit_fs));
    exit_process_died();
    exit_middle_process(&found.middle);
    twice_expect_middle(test, &found.middle, false);
    cut = last_step_group_start(exit_walk());
    CHECK(test, exit_file_read(file_copy, sizeof file_copy, &size));
    CHECK(test, cut > RAWFILE_HEADER_BYTES && cut < size);
    CHECK(test, exit_file_write(file_copy, cut));
    exit_process_died();
    exit_second_process(&found.last);
    CHECK(test, found.last.reopened);
    CHECK(test, found.last.deliveries.missing > 0);
    CHECK(test, !exit_crash_sound(&found.last));
}

CTEST_SUITE("twice_points_1", {"crash_twice_at_every_pair_recovers", t_crash_twice_at_every_pair_recovers},
            {"crash_twice_check_lost_group_of_the_middle_process_is_caught",
             t_crash_twice_check_lost_group_of_the_middle_process_is_caught})
