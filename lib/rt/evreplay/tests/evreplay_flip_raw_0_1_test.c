#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evreplay/tests/replay_flip.h"

static void check_tally(ctest_t *test, flip_tally tally) {
    CHECK(test, tally.ready);
    CHECK_EQ_U64(test, tally.first_wrong, UINT64_MAX);
    CHECK_EQ_U64(test, tally.wrong, 0);
}

static void t_raw_change_0(ctest_t *test) { check_tally(test, flip_raw_part(0)); }
static void t_raw_change_1(ctest_t *test) { check_tally(test, flip_raw_part(1)); }

CTEST_SUITE("evreplay_flip", {"every_raw_byte_change_is_corrupt_or_a_torn_tail_part_0", t_raw_change_0},
            {"every_raw_byte_change_is_corrupt_or_a_torn_tail_part_1", t_raw_change_1})
