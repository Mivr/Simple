#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ledger/tests/ledger_bench.h"

enum { NIGHT = BENCH_NIGHT };

static money_ledger_shared_ledger filled;

static bool fill_entries(uint32_t entries, int32_t amount_cents) {
    bench_fill(&filled, entries, amount_cents);
    return ledger_bench_preset(&filled);
}

static bool fill_counts(uint32_t counts) {
    bench_fill(&filled, 0, 0);
    for (uint32_t slot = 0; slot < counts; slot++) {
        filled.counts[slot] = (money_ledger_shared_count){.count = slot + 1u, .night = NIGHT - 1,
                                                          .recorded_by = BENCH_PERSON};
        filled.order[slot] = (uint16_t)(LEDGER_SHARED_ORDER_COUNT_BASE + slot);
    }
    filled.n_counts = counts;
    return ledger_bench_preset(&filled);
}

static uint32_t text_free(void) {
    money_ledger_shared_space space;
    return money_ledger_shared_space_of(bench_ledger(), &space) ? space.text_free : 0u;
}

static void t_entry_6144_is_accepted_and_6145_refused_full(ctest_t *test) {
    money_ledger_shared_space space;
    CHECK(test, bench_open());
    CHECK(test, fill_entries(LEDGER_SHARED_ENTRIES_CAP - 1u, 100));
    CHECK(test, money_ledger_shared_space_of(bench_ledger(), &space));
    CHECK_EQ_U64(test, space.entries_free, 1);
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_IN, 100, NIGHT), LEDGER_SHARED_ENTRIES_CAP);
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_IN, 100, NIGHT), 0);
    CHECK_EQ_U64(test, bench_last_reason(), LEDGER_REASON_FULL);
    CHECK_EQ_U64(test, bench_ledger()->n_entries, LEDGER_SHARED_ENTRIES_CAP);
    CHECK_EQ_I64(test, money_ledger_shared_balance(bench_ledger()), (int64_t)LEDGER_SHARED_ENTRIES_CAP * 100);
}

static void t_a_settled_count_needs_room_for_its_correction(ctest_t *test) {
    CHECK(test, bench_open());
    CHECK(test, fill_entries(LEDGER_SHARED_ENTRIES_CAP, 1));
    CHECK_EQ_U64(test, bench_record_cash(NIGHT, 6000, true), 0);
    CHECK_EQ_U64(test, bench_last_reason(), LEDGER_REASON_FULL);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT, LEDGER_SHARED_ENTRIES_CAP, true), 1);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT, 6000, false), 2);
    CHECK_EQ_U64(test, bench_ledger()->n_entries, LEDGER_SHARED_ENTRIES_CAP);
}

static void t_count_512_is_accepted_and_513_refused_full(ctest_t *test) {
    CHECK(test, bench_open());
    CHECK(test, fill_counts(LEDGER_SHARED_COUNTS_CAP - 1u));
    CHECK_EQ_U64(test, bench_record_cash(NIGHT, 0, false), LEDGER_SHARED_COUNTS_CAP);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT, 0, false), 0);
    CHECK_EQ_U64(test, bench_last_reason(), LEDGER_REASON_FULL);
    CHECK_EQ_U64(test, bench_ledger()->n_counts, LEDGER_SHARED_COUNTS_CAP);
    CHECK_EQ_U64(test, money_ledger_shared_last_count(bench_ledger(), NIGHT), LEDGER_SHARED_COUNTS_CAP);
}

static void t_void_512_is_accepted_and_513_refused_full(ctest_t *test) {
    bool all = true;
    CHECK(test, ledger_bench_open_direct());
    CHECK(test, fill_entries(LEDGER_SHARED_VOIDS_CAP + 1u, 100));
    for (uint32_t slot = 1; slot <= LEDGER_SHARED_VOIDS_CAP; slot++) all = all && bench_void_entry(slot, 0) == slot;
    CHECK(test, all);
    CHECK_EQ_U64(test, bench_void_entry(LEDGER_SHARED_VOIDS_CAP + 1u, 0), 0);
    CHECK_EQ_U64(test, bench_last_reason(), LEDGER_REASON_FULL);
    CHECK_EQ_I64(test, money_ledger_shared_balance(bench_ledger()), 100);
}

static void t_the_last_pool_byte_is_used_and_one_more_is_refused(ctest_t *test) {
    bench_entry entry = bench_cash(LEDGER_SHARED_IN, 100, NIGHT);
    bench_count count = bench_counting(NIGHT, 0, false);
    bench_void voiding = bench_voiding(1, "x");
    CHECK(test, bench_open());
    bench_fill(&filled, 0, 0);
    filled.pool_used = LEDGER_SHARED_TEXT_POOL - LEDGER_SHARED_COUNTERPARTY_MAX - 100u;
    CHECK(test, ledger_bench_preset(&filled));
    entry.counterparty = "CCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCC";
    entry.note = bench_repeat("n", 100);
    CHECK_EQ_U64(test, strlen(entry.counterparty), LEDGER_SHARED_COUNTERPARTY_MAX);
    CHECK_EQ_U64(test, bench_add(&entry), 1);
    CHECK_EQ_U64(test, bench_ledger()->pool_used, LEDGER_SHARED_TEXT_POOL);
    CHECK_EQ_U64(test, text_free(), 0);
    entry.counterparty = "A";
    entry.note = "";
    CHECK_EQ_U64(test, bench_entry_refusal(&entry), LEDGER_REASON_TEXTS_FULL);
    count.note = "n";
    CHECK_EQ_U64(test, bench_count_refusal(&count), LEDGER_REASON_TEXTS_FULL);
    CHECK_EQ_U64(test, bench_void_refusal(&voiding), LEDGER_REASON_TEXTS_FULL);
    entry.counterparty = "";
    CHECK_EQ_U64(test, bench_add(&entry), 2);
    CHECK_EQ_U64(test, bench_ledger()->n_texts_refused, 0);
}

static void t_space_reports_what_is_left(ctest_t *test) {
    money_ledger_shared_space space;
    CHECK(test, bench_open());
    CHECK(test, money_ledger_shared_space_of(bench_ledger(), &space));
    CHECK_EQ_U64(test, space.entries_free, LEDGER_SHARED_ENTRIES_CAP);
    CHECK_EQ_U64(test, space.counts_free, LEDGER_SHARED_COUNTS_CAP);
    CHECK_EQ_U64(test, space.voids_free, LEDGER_SHARED_VOIDS_CAP);
    CHECK_EQ_U64(test, space.text_free, LEDGER_SHARED_TEXT_POOL);
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_IN, 100, NIGHT), 1);
    CHECK_EQ_U64(test, bench_void_entry(1, 0), 1);
    CHECK_EQ_U64(test, bench_record_cash(NIGHT, 0, false), 1);
    CHECK(test, money_ledger_shared_space_of(bench_ledger(), &space));
    CHECK_EQ_U64(test, space.entries_free, LEDGER_SHARED_ENTRIES_CAP - 1);
    CHECK_EQ_U64(test, space.counts_free, LEDGER_SHARED_COUNTS_CAP - 1);
    CHECK_EQ_U64(test, space.voids_free, LEDGER_SHARED_VOIDS_CAP - 1);
    CHECK_EQ_U64(test, space.text_free, LEDGER_SHARED_TEXT_POOL - strlen("Invented Supplier") - strlen("entered twice"));
}

CTEST_SUITE("ledger_capacity",
    {"entry_6144_is_accepted_and_6145_refused_full", t_entry_6144_is_accepted_and_6145_refused_full},
    {"a_settled_count_needs_room_for_its_correction", t_a_settled_count_needs_room_for_its_correction},
    {"count_512_is_accepted_and_513_refused_full", t_count_512_is_accepted_and_513_refused_full},
    {"void_512_is_accepted_and_513_refused_full", t_void_512_is_accepted_and_513_refused_full},
    {"the_last_pool_byte_is_used_and_one_more_is_refused", t_the_last_pool_byte_is_used_and_one_more_is_refused},
    {"space_reports_what_is_left", t_space_reports_what_is_left})
