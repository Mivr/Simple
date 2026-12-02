#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evreplay/tests/replay_flip.h"

static void check_tally(ctest_t *test, flip_tally tally) {
    CHECK(test, tally.ready);
    CHECK_EQ_U64(test, tally.first_wrong, UINT64_MAX);
    CHECK_EQ_U64(test, tally.wrong, 0);
}

static void t_sealed_change_4(ctest_t *test) { check_tally(test, flip_sealed_part(4)); }
static void t_sealed_change_5(ctest_t *test) { check_tally(test, flip_sealed_part(5)); }
static void t_sealed_change_6(ctest_t *test) { check_tally(test, flip_sealed_part(6)); }
static void t_sealed_change_7(ctest_t *test) { check_tally(test, flip_sealed_part(7)); }

CTEST_SUITE("evreplay_flip", {"every_resealed_byte_change_is_detected_or_harmless_part_4", t_sealed_change_4},
            {"every_resealed_byte_change_is_detected_or_harmless_part_5", t_sealed_change_5},
            {"every_resealed_byte_change_is_detected_or_harmless_part_6", t_sealed_change_6},
            {"every_resealed_byte_change_is_detected_or_harmless_part_7", t_sealed_change_7})
