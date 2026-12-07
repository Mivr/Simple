#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/tests/fixture.h"

static evtest bench;

static void check_only_output(ctest_t *test, uint16_t kind, const void *expected, uint32_t bytes) {
    ev_head head = {0};
    const unsigned char *payload = NULL;
    CHECK_EQ_U64(test, evtest_output_count(&bench), 1);
    CHECK(test, evtest_output(&bench, 0, &head, &payload));
    if (payload == NULL) return;
    CHECK_EQ_U64(test, head.kind, kind);
    CHECK_EQ_MEM(test, payload, head.len, expected, bytes);
}

static void t_add_to_empty_counter_confirms_amount(ctest_t *test) {
    counts_added expected = {.ticket = 7, .counter = 3, .total = 25};
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, fixture_deliver_add(&bench, 3, 25), EVTEST_OK);
    check_only_output(test, COUNTS_ADDED, &expected, sizeof expected);
}

static void t_add_builds_on_folded_total(ctest_t *test) {
    counts_added expected = {.ticket = 7, .counter = 3, .total = 15};
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, fixture_fold_added(&bench, 3, 40), EVTEST_OK);
    CHECK_EQ_I64(test, fixture_deliver_add(&bench, 3, -25), EVTEST_OK);
    check_only_output(test, COUNTS_ADDED, &expected, sizeof expected);
}

static void t_add_past_the_limit_is_refused_full(ctest_t *test) {
    counts_refused expected = {.ticket = 7, .counter = 2, .reason = REFUSED_FULL, .reserved = 0};
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, fixture_fold_added(&bench, 2, FIXTURE_LIMIT), EVTEST_OK);
    CHECK_EQ_I64(test, fixture_deliver_add(&bench, 2, 1), EVTEST_OK);
    check_only_output(test, COUNTS_REFUSED, &expected, sizeof expected);
}

static void t_folded_added_sets_total(ctest_t *test) {
    const counts_totals *totals;
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, fixture_fold_added(&bench, 5, -12), EVTEST_OK);
    totals = fixture_state(&bench);
    CHECK(test, totals != NULL);
    if (totals == NULL) return;
    CHECK_EQ_I64(test, totals->total[4], -12);
    CHECK_EQ_U64(test, totals->changes, 1);
}

static void t_add_with_counter_zero_is_invalid(ctest_t *test) {
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, fixture_deliver_add(&bench, 0, 1), EVTEST_INVALID);
}

CTEST_SUITE("example",
            {"add_to_empty_counter_confirms_amount", t_add_to_empty_counter_confirms_amount},
            {"add_builds_on_folded_total", t_add_builds_on_folded_total},
            {"add_past_the_limit_is_refused_full", t_add_past_the_limit_is_refused_full},
            {"folded_added_sets_total", t_folded_added_sets_total},
            {"add_with_counter_zero_is_invalid", t_add_with_counter_zero_is_invalid})
