#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/blobs/tests/crash_kit.h"

static bool tear_at(uint32_t part, uint64_t torn) {
    if (!crash_prepare()) return false;
    for (uint32_t index = 0; index < part; index++) (void)fx_part(INK, CRASH_STREAM, index, CRASH_PART);
    fx_fault(SIMFS_FAULT_TORN_APPEND, torn);
    fx_fault(SIMFS_FAULT_DIE, 2);
    crash_parts(part);
    crash_close();
    if (!fx_one_answer(INK, IO_STORED_DISK)) return false;
    return crash_recovered(false, false);
}

static void tear_every_byte(ctest_t *test, uint32_t part) {
    uint32_t recovered = 0;
    for (uint64_t torn = 0; torn < CRASH_PART; torn++) recovered += tear_at(part, torn) ? 1u : 0u;
    CHECK_EQ_U64(test, recovered, CRASH_PART);
}

static void t_a_tear_at_every_byte_of_the_first_part_leaves_only_sound_files(ctest_t *test) {
    tear_every_byte(test, 0);
}

static void t_a_tear_at_every_byte_of_a_later_part_leaves_only_sound_files(ctest_t *test) {
    tear_every_byte(test, CRASH_PARTS - 1u);
}

CTEST_SUITE("blobs_tear",
            {"a_tear_at_every_byte_of_the_first_part_leaves_only_sound_files",
             t_a_tear_at_every_byte_of_the_first_part_leaves_only_sound_files},
            {"a_tear_at_every_byte_of_a_later_part_leaves_only_sound_files",
             t_a_tear_at_every_byte_of_a_later_part_leaves_only_sound_files})
