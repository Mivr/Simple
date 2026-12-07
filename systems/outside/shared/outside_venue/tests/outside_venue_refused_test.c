#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/shared/outside_venue/tests/outside_venue_bench.h"

static outside_venue_venue kept;
static outside_venue_venue before;

static bool fold_sample(unsigned index) {
    outside_venue_bench_sample sample;
    outside_venue_bench_sample_of(index, &sample);
    return outside_venue_bench_fold(sample.kind, sample.bytes, sample.length, true) == EVTEST_OK;
}

static bool prelude(unsigned count) {
    if (!outside_venue_bench_reset()) return false;
    for (unsigned index = 0; index < count; index++) {
        if (!fold_sample(index)) return false;
    }
    return true;
}

static evtest_rc refused_step(unsigned index) {
    outside_venue_bench_sample sample;
    outside_venue_bench_sample_of(index, &sample);
    outside_venue_bench_refusing(true);
    return outside_venue_bench_step(sample.kind, sample.bytes, sample.length);
}

static void check_copied(ctest_t *test, unsigned index) {
    CHECK(test, prelude(index));
    before = *outside_venue_bench_state();
    CHECK_EQ_I64(test, refused_step(index), EVTEST_REFUSED);
    kept = *outside_venue_bench_state();
    CHECK(test, memcmp(&before, &kept, sizeof kept) != 0);
    CHECK(test, prelude(index + 1u));
    CHECK_EQ_MEM(test, outside_venue_bench_state(), sizeof kept, &kept, sizeof kept);
}

static void t_a_refused_step_still_copies_the_fact(ctest_t *test) {
    for (unsigned index = 0; index < BENCH_SAMPLE_COUNT; index++) check_copied(test, index);
}

static void t_a_refused_event_set_is_still_copied(ctest_t *test) {
    check_copied(test, 0);
}

static void t_a_refused_event_named_is_still_copied(ctest_t *test) {
    check_copied(test, 1);
}

static void t_a_refused_event_slugged_is_still_copied(ctest_t *test) {
    check_copied(test, 2);
}

static void t_a_refused_event_series_set_is_still_copied(ctest_t *test) {
    check_copied(test, 3);
}

static void t_a_refused_series_set_is_still_copied(ctest_t *test) {
    check_copied(test, 4);
}

static void t_a_refused_event_removed_is_still_copied(ctest_t *test) {
    check_copied(test, 6);
}

static void t_a_refused_series_removed_is_still_copied(ctest_t *test) {
    check_copied(test, 8);
}

static void t_a_refused_reservation_set_is_still_copied(ctest_t *test) {
    check_copied(test, 9);
}

static void t_a_refused_requested_is_still_copied(ctest_t *test) {
    check_copied(test, 10);
}

static void t_a_refused_applied_is_still_copied(ctest_t *test) {
    check_copied(test, 12);
}

static void t_a_refused_failed_is_still_copied(ctest_t *test) {
    check_copied(test, 13);
}

static void t_a_refused_change_forgotten_is_still_copied(ctest_t *test) {
    check_copied(test, 14);
}

static void t_a_refused_reservation_removed_is_still_copied(ctest_t *test) {
    check_copied(test, 16);
}

static void t_a_refused_requested_still_hands_out_its_change(ctest_t *test) {
    outside_venue_outbound outbound;
    CHECK(test, prelude(10));
    CHECK_EQ_I64(test, refused_step(10), EVTEST_REFUSED);
    CHECK(test, outside_venue_next_outbound(outside_venue_bench_state(), &outbound));
    CHECK_EQ_U64(test, outbound.request.change, 1);
    CHECK(test, outside_venue_bench_is(outbound.text[RESERVATIONS_FIELD_NOTES - 1], "Window seat"));
}

static evtest_rc plain_step(unsigned index) {
    outside_venue_bench_sample sample;
    outside_venue_bench_sample_of(index, &sample);
    return outside_venue_bench_step(sample.kind, sample.bytes, sample.length);
}

static void t_a_step_that_is_not_refused_copies_the_fact(ctest_t *test) {
    CHECK(test, prelude(9));
    CHECK_EQ_I64(test, plain_step(9), EVTEST_OK);
    CHECK(test, outside_venue_bench_mirror(1) != NULL);
}

static void t_a_refused_step_leaves_a_state_that_refolds_the_same(ctest_t *test) {
    CHECK(test, prelude(BENCH_SAMPLE_COUNT - 1u));
    CHECK_EQ_I64(test, refused_step(BENCH_SAMPLE_COUNT - 1u), EVTEST_REFUSED);
    kept = *outside_venue_bench_state();
    CHECK_EQ_I64(test, evtest_kit_refold(outside_venue_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, outside_venue_bench_state(), sizeof kept, &kept, sizeof kept);
}

CTEST_SUITE("outside_venue_refused",
    {"a_refused_step_still_copies_the_fact", t_a_refused_step_still_copies_the_fact},
    {"a_refused_event_set_is_still_copied", t_a_refused_event_set_is_still_copied},
    {"a_refused_event_named_is_still_copied", t_a_refused_event_named_is_still_copied},
    {"a_refused_event_slugged_is_still_copied", t_a_refused_event_slugged_is_still_copied},
    {"a_refused_event_series_set_is_still_copied", t_a_refused_event_series_set_is_still_copied},
    {"a_refused_series_set_is_still_copied", t_a_refused_series_set_is_still_copied},
    {"a_refused_event_removed_is_still_copied", t_a_refused_event_removed_is_still_copied},
    {"a_refused_series_removed_is_still_copied", t_a_refused_series_removed_is_still_copied},
    {"a_refused_reservation_set_is_still_copied", t_a_refused_reservation_set_is_still_copied},
    {"a_refused_requested_is_still_copied", t_a_refused_requested_is_still_copied},
    {"a_refused_applied_is_still_copied", t_a_refused_applied_is_still_copied},
    {"a_refused_failed_is_still_copied", t_a_refused_failed_is_still_copied},
    {"a_refused_change_forgotten_is_still_copied", t_a_refused_change_forgotten_is_still_copied},
    {"a_refused_reservation_removed_is_still_copied", t_a_refused_reservation_removed_is_still_copied},
    {"a_refused_requested_still_hands_out_its_change", t_a_refused_requested_still_hands_out_its_change},
    {"a_step_that_is_not_refused_copies_the_fact", t_a_step_that_is_not_refused_copies_the_fact},
    {"a_refused_step_leaves_a_state_that_refolds_the_same", t_a_refused_step_leaves_a_state_that_refolds_the_same})
