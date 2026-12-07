#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ledger/tests/ledger_bench.h"

enum { NIGHT = BENCH_NIGHT };

static money_ledger_shared_ledger preset;
static money_ledger_shared_ledger before;

static void t_requests_on_stored_counters_past_their_limits_are_refused_full(ctest_t *test) {
    bench_entry opening = bench_typed(LEDGER_SHARED_IN, LEDGER_SHARED_KIND_OPENING, LEDGER_SHARED_CATEGORY_OPERATIONS, 1);
    CHECK(test, bench_open());
    bench_fill(&preset, 1, 100);
    preset.n_entries = UINT32_MAX;
    preset.n_counts = UINT32_MAX;
    preset.n_voids = UINT32_MAX;
    CHECK(test, ledger_bench_preset(&preset));
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_IN, 100, NIGHT), 0);
    CHECK_EQ_U64(test, bench_last_reason(), LEDGER_REASON_FULL);
    CHECK_EQ_U64(test, bench_entry_refusal(&opening), LEDGER_REASON_NOT_EMPTY);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT, 0, false), 0);
    CHECK_EQ_U64(test, bench_last_reason(), LEDGER_REASON_FULL);
    preset.n_entries = 1;
    preset.n_counts = 0;
    CHECK(test, ledger_bench_preset(&preset));
    CHECK_EQ_U64(test, bench_void_entry(1, 0), 0);
    CHECK_EQ_U64(test, bench_last_reason(), LEDGER_REASON_FULL);
}

static void t_a_stored_pool_past_its_size_refuses_every_text(ctest_t *test) {
    bench_entry entry = bench_cash(LEDGER_SHARED_IN, 100, NIGHT);
    CHECK(test, bench_open());
    bench_fill(&preset, 0, 0);
    preset.pool_used = UINT32_MAX;
    CHECK(test, ledger_bench_preset(&preset));
    CHECK_EQ_U64(test, bench_entry_refusal(&entry), LEDGER_REASON_TEXTS_FULL);
    entry.counterparty = "";
    entry.note = "x";
    CHECK_EQ_U64(test, bench_entry_refusal(&entry), LEDGER_REASON_TEXTS_FULL);
    CHECK_EQ_U64(test, bench_ledger()->n_entries, 0);
}

static void t_stored_amounts_at_int32_max_are_summed_without_overflow(ctest_t *test) {
    int64_t full = (int64_t)LEDGER_SHARED_ENTRIES_CAP * INT32_MAX;
    CHECK(test, bench_open());
    bench_fill(&preset, LEDGER_SHARED_ENTRIES_CAP, INT32_MAX);
    CHECK(test, ledger_bench_preset(&preset));
    CHECK_EQ_I64(test, money_ledger_shared_balance(bench_ledger()), full);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT, 0, true), 0);
    CHECK_EQ_U64(test, bench_last_reason(), LEDGER_REASON_BAD_AMOUNT);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT, LEDGER_SHARED_COUNT_MAX_CENTS, false), 1);
    CHECK_EQ_I64(test, bench_counted().book_cents, full);
    CHECK_EQ_U64(test, bench_counted().correction_entry, 0);
    for (uint32_t slot = 0; slot < LEDGER_SHARED_ENTRIES_CAP; slot++) preset.entries[slot].direction = LEDGER_SHARED_OUT;
    CHECK(test, ledger_bench_preset(&preset));
    CHECK_EQ_I64(test, money_ledger_shared_balance(bench_ledger()), -full);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT, LEDGER_SHARED_COUNT_MAX_CENTS, true), 0);
    CHECK_EQ_U64(test, bench_last_reason(), LEDGER_REASON_BAD_AMOUNT);
}

static void t_a_stored_entry_with_extreme_fields_is_voided_and_replaced(ctest_t *test) {
    bench_entry entry = bench_cash(LEDGER_SHARED_IN, 100, NIGHT);
    CHECK(test, bench_open());
    bench_fill(&preset, 1, INT32_MIN);
    preset.entries[0].night = INT32_MAX;
    preset.entries[0].direction = UINT8_MAX;
    preset.entries[0].kind = UINT8_MAX;
    preset.entries[0].recorded_utc = INT64_MIN;
    CHECK(test, ledger_bench_preset(&preset));
    CHECK_EQ_U64(test, bench_void_entry(1, 0), 1);
    entry.add.replaces = 1;
    CHECK_EQ_U64(test, bench_add(&entry), 2);
    CHECK_EQ_U64(test, money_ledger_shared_void_of(bench_ledger(), 1)->replaced_by, 2);
}

static void t_a_stored_entry_missing_from_the_order_is_before_any_count(ctest_t *test) {
    CHECK(test, bench_open());
    bench_fill(&preset, 2, 100);
    preset.order[1] = 0;
    CHECK(test, ledger_bench_preset(&preset));
    CHECK_EQ_U64(test, bench_void_entry(2, 0), 1);
    CHECK_EQ_U64(test, bench_voided().entry, 2);
    CHECK_EQ_U64(test, bench_void_entry(3, 0), 0);
    CHECK_EQ_U64(test, bench_last_reason(), LEDGER_REASON_UNKNOWN);
    preset.counts[0] = (money_ledger_shared_count){.count = 1, .night = NIGHT - 1, .recorded_by = BENCH_PERSON};
    preset.order[2] = LEDGER_SHARED_ORDER_COUNT_BASE;
    preset.n_counts = 1;
    CHECK(test, ledger_bench_preset(&preset));
    CHECK_EQ_U64(test, bench_void_entry(2, 0), 0);
    CHECK_EQ_U64(test, bench_last_reason(), LEDGER_REASON_BEFORE_COUNT);
    CHECK_EQ_U64(test, bench_void_entry(2, LEDGER_SHARED_FLAG_BEFORE_COUNT), 1);
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    bench_entry entry = bench_cash(LEDGER_SHARED_OUT, 700, NIGHT);
    CHECK(test, bench_open());
    entry.note = "invented note";
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_IN, 5000, NIGHT - 1), 1);
    CHECK_EQ_U64(test, bench_add(&entry), 2);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT, 4000, true), 1);
    CHECK_EQ_U64(test, bench_void_entry(2, LEDGER_SHARED_FLAG_BEFORE_COUNT), 1);
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_IN, 0, NIGHT), 0);
    before = *bench_ledger();
    CHECK_EQ_I64(test, evtest_kit_refold(money_ledger_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, bench_ledger(), sizeof before, &before, sizeof before);
    CHECK_EQ_U64(test, before.n_entries, 3);
    CHECK_EQ_U64(test, before.n_rejected, 1);
}

static void t_a_step_older_than_the_last_is_handled(ctest_t *test) {
    CHECK(test, bench_open());
    ledger_bench_at(bench_time_of(NIGHT + 2));
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_IN, 100, NIGHT + 2), 1);
    ledger_bench_at(bench_time_of(NIGHT));
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_IN, 100, NIGHT + 1), 0);
    CHECK_EQ_U64(test, bench_last_reason(), LEDGER_REASON_BAD_NIGHT);
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_IN, 100, NIGHT), 2);
    CHECK_EQ_I64(test, money_ledger_shared_entry(bench_ledger(), 2)->recorded_utc, bench_time_of(NIGHT) / BENCH_MICROS);
    CHECK(test, strcmp(bench_order(), "e2 e1") == 0);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT, 0, false), 0);
    CHECK_EQ_U64(test, bench_last_reason(), LEDGER_REASON_COUNT_NOT_LAST);
}

static void t_a_step_of_unknown_time_decides_nothing_that_needs_it(ctest_t *test) {
    CHECK(test, bench_open());
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_IN, 100, NIGHT), 1);
    ledger_bench_at(INT64_MIN);
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_IN, 100, NIGHT), 0);
    CHECK_EQ_U64(test, bench_last_reason(), LEDGER_REASON_BAD_FIELD);
    CHECK_EQ_U64(test, bench_void_entry(1, 0), 0);
    CHECK_EQ_U64(test, bench_last_reason(), LEDGER_REASON_BAD_FIELD);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT, 0, false), 0);
    CHECK_EQ_U64(test, bench_last_reason(), LEDGER_REASON_BAD_FIELD);
    CHECK_EQ_U64(test, bench_ledger()->n_entries, 1);
    CHECK_EQ_U64(test, bench_ledger()->n_rejected, 3);
}

CTEST_SUITE("ledger_stored",
    {"requests_on_stored_counters_past_their_limits_are_refused_full",
     t_requests_on_stored_counters_past_their_limits_are_refused_full},
    {"a_stored_pool_past_its_size_refuses_every_text", t_a_stored_pool_past_its_size_refuses_every_text},
    {"stored_amounts_at_int32_max_are_summed_without_overflow",
     t_stored_amounts_at_int32_max_are_summed_without_overflow},
    {"a_stored_entry_with_extreme_fields_is_voided_and_replaced",
     t_a_stored_entry_with_extreme_fields_is_voided_and_replaced},
    {"a_stored_entry_missing_from_the_order_is_before_any_count",
     t_a_stored_entry_missing_from_the_order_is_before_any_count},
    {"refold_gives_the_same_state", t_refold_gives_the_same_state},
    {"a_step_older_than_the_last_is_handled", t_a_step_older_than_the_last_is_handled},
    {"a_step_of_unknown_time_decides_nothing_that_needs_it",
     t_a_step_of_unknown_time_decides_nothing_that_needs_it})
