#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/tests/fixture.h"

static evtest bench;
static evtest unopened;

static evtest_rc fold_raw(uint16_t kind, const void *payload, uint32_t len, bool stored) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = 900, .stored = stored};
    return evtest_fold(&bench, &event);
}

static void t_fold_changes_state_by_the_fold_rows(ctest_t *test) {
    const counts_totals *totals;
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, fixture_fold_added(&bench, 5, -12), EVTEST_OK);
    totals = fixture_state(&bench);
    CHECK(test, totals != NULL);
    if (totals == NULL) return;
    CHECK_EQ_I64(test, totals->total[4], -12);
    CHECK_EQ_U64(test, totals->changes, 1);
}

static void t_fold_numbers_events_from_one(ctest_t *test) {
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, fixture_fold_added(&bench, 1, 1), EVTEST_OK);
    CHECK_EQ_U64(test, fixture_state(&bench)->last_seq, 1);
    CHECK_EQ_I64(test, fixture_fold_added(&bench, 1, 2), EVTEST_OK);
    CHECK_EQ_U64(test, fixture_state(&bench)->last_seq, 2);
    CHECK_EQ_U64(test, evtest_next_seq(&bench), 3);
}

static void t_fold_gives_the_fold_the_time_of_the_event(ctest_t *test) {
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, fixture_fold_added(&bench, 1, 1), EVTEST_OK);
    CHECK_EQ_I64(test, fixture_state(&bench)->last_time, 900);
}

static void t_fold_checks_layout_and_values(ctest_t *test) {
    counts_added added = {.ticket = 3, .counter = FIXTURE_COUNTERS + 1, .total = 1};
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, fold_raw(COUNTS_ADDED, &added, sizeof added, false), EVTEST_INVALID);
    added.counter = 1;
    added.total = FIXTURE_LIMIT + 1;
    CHECK_EQ_I64(test, fold_raw(COUNTS_ADDED, &added, sizeof added, false), EVTEST_INVALID);
    CHECK_EQ_U64(test, fixture_state(&bench)->changes, 0);
    CHECK_EQ_U64(test, evtest_next_seq(&bench), 1);
}

static void t_fold_stored_skips_the_value_check_only(ctest_t *test) {
    counts_added added = {.ticket = 3, .counter = 2, .total = 5 * FIXTURE_LIMIT};
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, fold_raw(COUNTS_ADDED, &added, sizeof added, true), EVTEST_OK);
    CHECK_EQ_I64(test, fixture_state(&bench)->total[1], 5 * FIXTURE_LIMIT);
    added.counter = 500;
    CHECK_EQ_I64(test, fold_raw(COUNTS_ADDED, &added, sizeof added, true), EVTEST_OK);
    CHECK_EQ_U64(test, fixture_state(&bench)->changes, 1);
    CHECK_EQ_U64(test, evtest_next_seq(&bench), 3);
}

static void t_fold_stored_still_checks_layout(ctest_t *test) {
    counts_added added = {.ticket = 3, .counter = 2, .total = 5};
    unsigned char longer[sizeof added + 8] = {0};
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, fold_raw(COUNTS_ADDED, &added, sizeof added - 1, true), EVTEST_INVALID);
    CHECK_EQ_I64(test, fold_raw(COUNTS_ADDED, longer, sizeof longer, true), EVTEST_INVALID);
    CHECK_EQ_I64(test, fold_raw(COUNTS_ADDED, NULL, 0, true), EVTEST_INVALID);
    CHECK_EQ_U64(test, evtest_next_seq(&bench), 1);
}

static void t_fold_stored_still_checks_reserved_bytes(ctest_t *test) {
    counts_refused refused = {.ticket = 1, .counter = 1, .reason = REFUSED_FULL, .reserved = 9};
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, fold_raw(COUNTS_REFUSED, &refused, sizeof refused, true), EVTEST_INVALID);
    refused.reserved = 0;
    refused.reason = 77;
    CHECK_EQ_I64(test, fold_raw(COUNTS_REFUSED, &refused, sizeof refused, true), EVTEST_OK);
    CHECK_EQ_I64(test, fold_raw(COUNTS_REFUSED, &refused, sizeof refused, false), EVTEST_INVALID);
}

static void t_fold_unknown_kind(ctest_t *test) {
    counts_added added = {.ticket = 3, .counter = 2, .total = 5};
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, fold_raw(COUNTS_POKE + 1, &added, sizeof added, false), EVTEST_UNKNOWN_KIND);
    CHECK_EQ_I64(test, fold_raw(2 * EV_SCOPE_KINDS, &added, sizeof added, false), EVTEST_UNKNOWN_KIND);
    CHECK_EQ_I64(test, fold_raw(EV_NO_KIND, &added, sizeof added, true), EVTEST_UNKNOWN_KIND);
    CHECK_EQ_U64(test, evtest_next_seq(&bench), 1);
}

static void t_fold_of_a_kind_without_fold_rows_only_takes_a_number(ctest_t *test) {
    counts_add add = {.ticket = 1, .counter = 1, .amount = 1, .reserved = 0};
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, fold_raw(COUNTS_ADD, &add, sizeof add, false), EVTEST_OK);
    CHECK_EQ_U64(test, fixture_state(&bench)->changes, 0);
    CHECK_EQ_U64(test, evtest_next_seq(&bench), 2);
}

static void t_fold_reaches_system_scope_selectors_and_runtime_kinds(ctest_t *test) {
    ev_started started = {.starts = 9};
    const fixture_clock_state *clock;
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, fold_raw(EV_KIND_STARTED, &started, sizeof started, false), EVTEST_OK);
    clock = evtest_state(&bench, "fixture.starts", NULL);
    CHECK(test, clock != NULL);
    if (clock != NULL) CHECK_EQ_U64(test, clock->starts, 9);
}

static void t_fold_keeps_the_outputs_of_the_last_deliver(ctest_t *test) {
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, fixture_deliver_add(&bench, 1, 4), EVTEST_OK);
    CHECK_EQ_I64(test, fixture_fold_added(&bench, 2, 1), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&bench), 1);
}

static void t_fold_accepts_an_output_of_the_same_bench(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    evtest_event event;
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, fixture_deliver_add(&bench, 4, 30), EVTEST_OK);
    CHECK(test, evtest_output(&bench, 0, &head, &payload));
    event = (evtest_event){.kind = head.kind, .len = head.len, .payload = payload, .time_us = head.time_us};
    CHECK_EQ_I64(test, evtest_fold(&bench, &event), EVTEST_OK);
    CHECK_EQ_I64(test, fixture_state(&bench)->total[3], 30);
}

static void t_fold_arguments(ctest_t *test) {
    evtest_event event = {.kind = COUNTS_ADDED, .len = 16, .payload = NULL};
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, evtest_fold(NULL, &event), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_fold(&bench, NULL), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_fold(&bench, &event), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_fold(&unopened, &event), EVTEST_ARG);
}

static void t_fold_length_above_the_payload_cap_is_invalid(ctest_t *test) {
    counts_added added = {.ticket = 3, .counter = 2, .total = 5};
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, fold_raw(COUNTS_ADDED, &added, EV_MAX_PAYLOAD_BYTES + 1, true), EVTEST_INVALID);
    CHECK_EQ_I64(test, fold_raw(COUNTS_ADDED, &added, UINT32_MAX, true), EVTEST_INVALID);
}

static void t_fold_numbers_stop_before_they_could_wrap(ctest_t *test) {
    counts_added added = {.ticket = 3, .counter = 2, .total = 5};
    CHECK(test, evtest_fixture_open(&bench, "counts.counter"));
    bench.next_seq = UINT64_MAX - EV_MAX_STEP_BYTES;
    CHECK_EQ_I64(test, fold_raw(COUNTS_ADDED, &added, sizeof added, false), EVTEST_OK);
    CHECK_EQ_I64(test, fold_raw(COUNTS_ADDED, &added, sizeof added, false), EVTEST_ARG);
    CHECK_EQ_U64(test, evtest_next_seq(&bench), UINT64_MAX - EV_MAX_STEP_BYTES + 1);
}

CTEST_SUITE("fold",
            {"fold_changes_state_by_the_fold_rows", t_fold_changes_state_by_the_fold_rows},
            {"fold_numbers_events_from_one", t_fold_numbers_events_from_one},
            {"fold_gives_the_fold_the_time_of_the_event", t_fold_gives_the_fold_the_time_of_the_event},
            {"fold_checks_layout_and_values", t_fold_checks_layout_and_values},
            {"fold_stored_skips_the_value_check_only", t_fold_stored_skips_the_value_check_only},
            {"fold_stored_still_checks_layout", t_fold_stored_still_checks_layout},
            {"fold_stored_still_checks_reserved_bytes", t_fold_stored_still_checks_reserved_bytes},
            {"fold_unknown_kind", t_fold_unknown_kind},
            {"fold_of_a_kind_without_fold_rows_only_takes_a_number",
             t_fold_of_a_kind_without_fold_rows_only_takes_a_number},
            {"fold_reaches_system_scope_selectors_and_runtime_kinds",
             t_fold_reaches_system_scope_selectors_and_runtime_kinds},
            {"fold_keeps_the_outputs_of_the_last_deliver", t_fold_keeps_the_outputs_of_the_last_deliver},
            {"fold_accepts_an_output_of_the_same_bench", t_fold_accepts_an_output_of_the_same_bench},
            {"fold_arguments", t_fold_arguments},
            {"fold_length_above_the_payload_cap_is_invalid", t_fold_length_above_the_payload_cap_is_invalid},
            {"fold_numbers_stop_before_they_could_wrap", t_fold_numbers_stop_before_they_could_wrap})
