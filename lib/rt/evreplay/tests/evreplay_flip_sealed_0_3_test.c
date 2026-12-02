#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evreplay/tests/replay_flip.h"

static void check_tally(ctest_t *test, flip_tally tally) {
    CHECK(test, tally.ready);
    CHECK_EQ_U64(test, tally.first_wrong, UINT64_MAX);
    CHECK_EQ_U64(test, tally.wrong, 0);
}

static void t_sealed_change_0(ctest_t *test) { check_tally(test, flip_sealed_part(0)); }
static void t_sealed_change_1(ctest_t *test) { check_tally(test, flip_sealed_part(1)); }
static void t_sealed_change_2(ctest_t *test) { check_tally(test, flip_sealed_part(2)); }
static void t_sealed_change_3(ctest_t *test) { check_tally(test, flip_sealed_part(3)); }

CTEST_SUITE("evreplay_flip", {"every_resealed_byte_change_is_detected_or_harmless_part_0", t_sealed_change_0},
            {"every_resealed_byte_change_is_detected_or_harmless_part_1", t_sealed_change_1},
            {"every_resealed_byte_change_is_detected_or_harmless_part_2", t_sealed_change_2},
            {"every_resealed_byte_change_is_detected_or_harmless_part_3", t_sealed_change_3})
