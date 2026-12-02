#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/counts/counter/counter.h"

enum { AREA_BYTES = 4096 };

static _Alignas(8) unsigned char bench_area[AREA_BYTES];
static counter_state bench_counter_state;
static evtest bench;

static const ev_instance bench_instances[] = {
    {.module = &counter_module, .state = &bench_counter_state, .state_bytes = sizeof bench_counter_state},
};

static const ev_subsystem bench_subsystem = {
    .name = "counts", .catalog = &counts_catalog, .instances = bench_instances, .instance_count = 1};

static bool open_bench(void) {
    evtest_config config = {.system_name = "demo_tally", .subsystem = &bench_subsystem, .module = "counts.counter",
                            .area = bench_area, .area_bytes = sizeof bench_area};
    evwire_report report;
    return evtest_open(&bench, &config, &report) == EVTEST_OK;
}

static evtest_rc deliver_add_as(uint32_t counter, int32_t amount, bool stored) {
    counts_add add = {.ticket = 7, .counter = counter, .amount = amount};
    evtest_event event = {.kind = COUNTS_ADD, .len = sizeof add, .payload = &add, .time_us = 1000, .stored = stored};
    return evtest_deliver(&bench, &event);
}

static evtest_rc deliver_add(uint32_t counter, int32_t amount) {
    return deliver_add_as(counter, amount, false);
}

static evtest_rc fold_added_as(uint32_t counter, int64_t total, bool stored) {
    counts_added added = {.ticket = 3, .total = total, .counter = counter};
    evtest_event event = {.kind = COUNTS_ADDED, .len = sizeof added, .payload = &added, .time_us = 900,
                          .stored = stored};
    return evtest_fold(&bench, &event);
}

static evtest_rc fold_added(uint32_t counter, int64_t total) {
    return fold_added_as(counter, total, false);
}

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
    counts_added expected = {.ticket = 7, .total = 25, .counter = 3};
    CHECK(test, open_bench());
    CHECK_EQ_I64(test, deliver_add(3, 25), EVTEST_OK);
    check_only_output(test, COUNTS_ADDED, &expected, sizeof expected);
}

static void t_add_builds_on_folded_total(ctest_t *test) {
    counts_added expected = {.ticket = 7, .total = 15, .counter = 3};
    CHECK(test, open_bench());
    CHECK_EQ_I64(test, fold_added(3, 40), EVTEST_OK);
    CHECK_EQ_I64(test, deliver_add(3, -25), EVTEST_OK);
    check_only_output(test, COUNTS_ADDED, &expected, sizeof expected);
}

static void t_add_to_counter_past_64_is_refused_unknown(ctest_t *test) {
    counts_refused expected = {.ticket = 7, .counter = 65, .reason = COUNTS_REFUSED_UNKNOWN};
    CHECK(test, open_bench());
    CHECK_EQ_I64(test, deliver_add(65, 1), EVTEST_OK);
    check_only_output(test, COUNTS_REFUSED, &expected, sizeof expected);
}

static void t_add_past_total_limit_is_refused_full(ctest_t *test) {
    counts_refused expected = {.ticket = 7, .counter = 2, .reason = COUNTS_REFUSED_FULL};
    CHECK(test, open_bench());
    CHECK_EQ_I64(test, fold_added(2, COUNTS_TOTAL_LIMIT), EVTEST_OK);
    CHECK_EQ_I64(test, deliver_add(2, 1), EVTEST_OK);
    check_only_output(test, COUNTS_REFUSED, &expected, sizeof expected);
}

static void t_folded_added_sets_total(ctest_t *test) {
    uint32_t bytes = 0;
    const counter_totals *totals;
    CHECK(test, open_bench());
    CHECK_EQ_I64(test, fold_added(5, -12), EVTEST_OK);
    totals = evtest_state(&bench, "counts.totals", &bytes);
    CHECK(test, totals != NULL && bytes == sizeof(counter_totals));
    if (totals == NULL) return;
    CHECK_EQ_I64(test, totals->total[4], -12);
    CHECK_EQ_U64(test, totals->changes, 1);
}

static void t_add_with_counter_zero_is_invalid(ctest_t *test) {
    CHECK(test, open_bench());
    CHECK_EQ_I64(test, deliver_add(0, 1), EVTEST_INVALID);
}

static void t_stored_add_with_counter_zero_is_refused_unknown(ctest_t *test) {
    counts_refused expected = {.ticket = 7, .counter = 0, .reason = COUNTS_REFUSED_UNKNOWN};
    CHECK(test, open_bench());
    CHECK_EQ_I64(test, deliver_add_as(0, 1, true), EVTEST_OK);
    check_only_output(test, COUNTS_REFUSED, &expected, sizeof expected);
}

static void t_stored_added_past_64_changes_nothing(ctest_t *test) {
    uint32_t bytes = 0;
    const counter_totals *totals;
    CHECK(test, open_bench());
    CHECK_EQ_I64(test, fold_added_as(500, 7, true), EVTEST_OK);
    totals = evtest_state(&bench, "counts.totals", &bytes);
    CHECK(test, totals != NULL);
    if (totals == NULL) return;
    CHECK_EQ_U64(test, totals->changes, 0);
}

CTEST_SUITE("counter",
            {"add_to_empty_counter_confirms_amount", t_add_to_empty_counter_confirms_amount},
            {"add_builds_on_folded_total", t_add_builds_on_folded_total},
            {"add_to_counter_past_64_is_refused_unknown", t_add_to_counter_past_64_is_refused_unknown},
            {"add_past_total_limit_is_refused_full", t_add_past_total_limit_is_refused_full},
            {"folded_added_sets_total", t_folded_added_sets_total},
            {"add_with_counter_zero_is_invalid", t_add_with_counter_zero_is_invalid},
            {"stored_add_with_counter_zero_is_refused_unknown", t_stored_add_with_counter_zero_is_refused_unknown},
            {"stored_added_past_64_changes_nothing", t_stored_added_past_64_changes_nothing})
