#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/demo_tally/counts/counter/tests/counter_bench.h"

static void t_added_bytes_are_pinned_exactly(ctest_t *test) {
    static const unsigned char expected[] = {0x07, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x19, 0x00, 0x00, 0x00,
                                             0x00, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_add(3, 25, false), EVTEST_OK);
    CHECK(test, evtest_only_output(counter_bench_get(), &(evtest_expect){COUNTS_ADDED, sizeof expected, expected}));
}

static void t_negative_total_bytes_are_pinned_exactly(ctest_t *test) {
    static const unsigned char expected[] = {0x07, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xF8, 0xFF, 0xFF, 0xFF,
                                             0xFF, 0xFF, 0xFF, 0xFF, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_add(2, -8, false), EVTEST_OK);
    CHECK(test, evtest_only_output(counter_bench_get(), &(evtest_expect){COUNTS_ADDED, sizeof expected, expected}));
}

static void t_refused_bytes_are_pinned_exactly(ctest_t *test) {
    static const unsigned char expected[] = {0x07, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                                             0x41, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00};
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_add(65, 1, false), EVTEST_OK);
    CHECK(test, evtest_only_output(counter_bench_get(), &(evtest_expect){COUNTS_REFUSED, sizeof expected, expected}));
}

static void t_full_refusal_bytes_are_pinned_exactly(ctest_t *test) {
    static const unsigned char expected[] = {0x07, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                                             0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00};
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_added(1, 5000, false), EVTEST_OK);
    CHECK_EQ_I64(test, counter_bench_add(1, 1, false), EVTEST_OK);
    CHECK(test, evtest_only_output(counter_bench_get(), &(evtest_expect){COUNTS_REFUSED, sizeof expected, expected}));
}

static void t_output_carries_the_cause_and_the_time_of_the_add(ctest_t *test) {
    ev_head head = {0};
    const unsigned char *payload = NULL;
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_add(3, 1, false), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(counter_bench_get()), 1);
    CHECK(test, evtest_output(counter_bench_get(), 0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, COUNTS_ADDED);
    CHECK_EQ_U64(test, head.cause, 1);
    CHECK_EQ_U64(test, head.seq, 2);
    CHECK_EQ_I64(test, head.time_us, 1000);
    CHECK_EQ_U64(test, head.len, COUNTS_ADDED_BYTES);
}

static void t_refusal_carries_the_refused_kind_and_length(ctest_t *test) {
    ev_head head = {0};
    const unsigned char *payload = NULL;
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_add(65, 1, false), EVTEST_OK);
    CHECK(test, evtest_output(counter_bench_get(), 0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, COUNTS_REFUSED);
    CHECK_EQ_U64(test, head.len, COUNTS_REFUSED_BYTES);
    CHECK_EQ_I64(test, evtest_refusal(counter_bench_get()), EV_REFUSED_NONE);
}

static void t_a_delivery_changes_no_state(ctest_t *test) {
    const counter_totals *totals;
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_add(3, 25, false), EVTEST_OK);
    CHECK_EQ_I64(test, counter_bench_add(3, 25, false), EVTEST_OK);
    totals = counter_bench_totals();
    CHECK(test, totals != NULL);
    if (totals == NULL) return;
    CHECK_EQ_I64(test, totals->total[2], 0);
    CHECK_EQ_U64(test, totals->changes, 0);
}

static void t_a_refusal_changes_no_state(ctest_t *test) {
    const counter_totals *totals;
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_added(3, 5000, false), EVTEST_OK);
    CHECK_EQ_I64(test, counter_bench_add(3, 1, false), EVTEST_OK);
    totals = counter_bench_totals();
    CHECK(test, totals != NULL);
    if (totals == NULL) return;
    CHECK_EQ_I64(test, totals->total[2], 5000);
    CHECK_EQ_U64(test, totals->changes, 1);
}

static void t_a_second_delivery_replaces_the_outputs_of_the_first(ctest_t *test) {
    counts_added expected = {.ticket = 7, .total = 2, .counter = 3};
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_add(3, 1, false), EVTEST_OK);
    CHECK_EQ_I64(test, counter_bench_add(3, 2, false), EVTEST_OK);
    CHECK(test, evtest_only_output(counter_bench_get(), &(evtest_expect){COUNTS_ADDED, sizeof expected, &expected}));
}

static void t_the_label_tail_of_an_add_is_accepted_and_ignored(ctest_t *test) {
    unsigned char bytes[COUNTS_ADD_BYTES + COUNTS_LABEL_MAX] = {0};
    counts_add add = {.ticket = 7, .counter = 3, .amount = 4, .label_bytes = COUNTS_LABEL_MAX};
    counts_added expected = {.ticket = 7, .total = 4, .counter = 3};
    memcpy(bytes, &add, sizeof add);
    memset(bytes + sizeof add, 'x', COUNTS_LABEL_MAX);
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_deliver(COUNTS_ADD, bytes, sizeof bytes, false), EVTEST_OK);
    CHECK(test, evtest_only_output(counter_bench_get(), &(evtest_expect){COUNTS_ADDED, sizeof expected, &expected}));
}

static void t_a_label_of_thirty_three_is_invalid(ctest_t *test) {
    unsigned char bytes[COUNTS_ADD_BYTES + COUNTS_LABEL_MAX + 1] = {0};
    counts_add add = {.ticket = 7, .counter = 3, .amount = 4, .label_bytes = COUNTS_LABEL_MAX + 1};
    memcpy(bytes, &add, sizeof add);
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_deliver(COUNTS_ADD, bytes, sizeof bytes, false), EVTEST_INVALID);
    CHECK_EQ_I64(test, counter_bench_deliver(COUNTS_ADD, bytes, COUNTS_ADD_BYTES + COUNTS_LABEL_MAX, false),
                 EVTEST_INVALID);
}

static void t_a_tail_that_differs_from_label_bytes_is_invalid_even_stored(ctest_t *test) {
    unsigned char bytes[COUNTS_ADD_BYTES + 4] = {0};
    counts_add add = {.ticket = 7, .counter = 3, .amount = 4, .label_bytes = 2};
    memcpy(bytes, &add, sizeof add);
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_deliver(COUNTS_ADD, bytes, sizeof bytes, true), EVTEST_INVALID);
    CHECK_EQ_I64(test, counter_bench_deliver(COUNTS_ADD, bytes, COUNTS_ADD_BYTES, true), EVTEST_INVALID);
}

static void t_a_short_or_dirty_add_is_invalid_even_stored(ctest_t *test) {
    counts_add add = {.ticket = 7, .counter = 3, .amount = 4};
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_deliver(COUNTS_ADD, &add, sizeof add - 1, true), EVTEST_INVALID);
    add.reserved[5] = 1;
    CHECK_EQ_I64(test, counter_bench_deliver(COUNTS_ADD, &add, sizeof add, true), EVTEST_INVALID);
}

static void t_the_module_handles_nothing_but_add(ctest_t *test) {
    counts_added added = {.ticket = 1, .total = 1, .counter = 1};
    counts_refused refused = {.ticket = 1, .counter = 1, .reason = 1};
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_deliver(COUNTS_ADDED, &added, sizeof added, false), EVTEST_NOT_HANDLED);
    CHECK_EQ_I64(test, counter_bench_deliver(COUNTS_REFUSED, &refused, sizeof refused, false), EVTEST_NOT_HANDLED);
}

static void t_a_kind_of_no_entry_is_unknown(ctest_t *test) {
    counts_add add = {.ticket = 1, .counter = 1};
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_deliver(COUNTS_CALLER_REFUSED + 1, &add, sizeof add, false), EVTEST_UNKNOWN_KIND);
}

CTEST_SUITE("counter_output",
            {"added_bytes_are_pinned_exactly", t_added_bytes_are_pinned_exactly},
            {"negative_total_bytes_are_pinned_exactly", t_negative_total_bytes_are_pinned_exactly},
            {"refused_bytes_are_pinned_exactly", t_refused_bytes_are_pinned_exactly},
            {"full_refusal_bytes_are_pinned_exactly", t_full_refusal_bytes_are_pinned_exactly},
            {"output_carries_the_cause_and_the_time_of_the_add", t_output_carries_the_cause_and_the_time_of_the_add},
            {"refusal_carries_the_refused_kind_and_length", t_refusal_carries_the_refused_kind_and_length},
            {"a_delivery_changes_no_state", t_a_delivery_changes_no_state},
            {"a_refusal_changes_no_state", t_a_refusal_changes_no_state},
            {"a_second_delivery_replaces_the_outputs_of_the_first", t_a_second_delivery_replaces_the_outputs_of_the_first},
            {"the_label_tail_of_an_add_is_accepted_and_ignored", t_the_label_tail_of_an_add_is_accepted_and_ignored},
            {"a_label_of_thirty_three_is_invalid", t_a_label_of_thirty_three_is_invalid},
            {"a_tail_that_differs_from_label_bytes_is_invalid_even_stored",
             t_a_tail_that_differs_from_label_bytes_is_invalid_even_stored},
            {"a_short_or_dirty_add_is_invalid_even_stored", t_a_short_or_dirty_add_is_invalid_even_stored},
            {"the_module_handles_nothing_but_add", t_the_module_handles_nothing_but_add},
            {"a_kind_of_no_entry_is_unknown", t_a_kind_of_no_entry_is_unknown})
