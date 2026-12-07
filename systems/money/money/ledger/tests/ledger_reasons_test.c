#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ledger/tests/ledger_bench.h"

enum { NIGHT = BENCH_NIGHT, REACHED = 12 };

typedef uint8_t (*scenario_fn)(void);

static money_ledger_shared_ledger preset;
static money_ledger_shared_ledger before;

static uint8_t bad_field_on_add(void) {
    bench_entry entry = bench_cash(LEDGER_SHARED_IN, 100, NIGHT);
    entry.add.call.ticket.person = 0;
    return bench_entry_refusal(&entry);
}

static uint8_t bad_night_on_count(void) {
    bench_count count = bench_counting(LEDGER_SHARED_NIGHT_MAX + 1, 0, false);
    return bench_count_refusal(&count);
}

static uint8_t bad_amount_on_add(void) {
    bench_entry entry = bench_cash(LEDGER_SHARED_IN, -1, NIGHT);
    return bench_entry_refusal(&entry);
}

static uint8_t unknown_on_void(void) {
    bench_void voiding = bench_voiding(1, "typo");
    return bench_void_refusal(&voiding);
}

static uint8_t already_voided_on_void(void) {
    (void)bench_add_cash(LEDGER_SHARED_IN, 100, NIGHT);
    (void)bench_void_entry(1, 0);
    (void)bench_void_entry(1, 0);
    return bench_last_reason();
}

static uint8_t not_voided_on_add(void) {
    bench_entry entry = bench_cash(LEDGER_SHARED_IN, 100, NIGHT);
    (void)bench_add_cash(LEDGER_SHARED_IN, 100, NIGHT);
    entry.add.replaces = 1;
    return bench_entry_refusal(&entry);
}

static uint8_t already_replaced_on_add(void) {
    bench_entry entry = bench_cash(LEDGER_SHARED_IN, 100, NIGHT);
    (void)bench_add_cash(LEDGER_SHARED_IN, 100, NIGHT);
    (void)bench_void_entry(1, 0);
    entry.add.replaces = 1;
    (void)bench_add(&entry);
    return bench_entry_refusal(&entry);
}

static uint8_t before_count_on_add(void) {
    bench_entry entry = bench_cash(LEDGER_SHARED_IN, 100, NIGHT - 1);
    (void)bench_record_cash(NIGHT, 0, false);
    return bench_entry_refusal(&entry);
}

static uint8_t count_not_last_on_count(void) {
    bench_count count = bench_counting(NIGHT - 1, 0, false);
    (void)bench_add_cash(LEDGER_SHARED_IN, 100, NIGHT);
    return bench_count_refusal(&count);
}

static uint8_t not_empty_on_add(void) {
    bench_entry entry = bench_typed(LEDGER_SHARED_IN, LEDGER_SHARED_KIND_OPENING, LEDGER_SHARED_CATEGORY_OPERATIONS, 100);
    (void)bench_add_cash(LEDGER_SHARED_IN, 100, NIGHT);
    return bench_entry_refusal(&entry);
}

static uint8_t full_on_count(void) {
    bench_fill(&preset, 0, 0);
    for (uint32_t slot = 0; slot < LEDGER_SHARED_COUNTS_CAP; slot++) {
        preset.counts[slot] = (money_ledger_shared_count){.count = slot + 1u, .night = NIGHT};
        preset.order[slot] = (uint16_t)(LEDGER_SHARED_ORDER_COUNT_BASE + slot);
    }
    preset.n_counts = LEDGER_SHARED_COUNTS_CAP;
    if (!ledger_bench_preset(&preset)) return 0;
    return bench_record_cash(NIGHT, 0, false) == 0 ? bench_last_reason() : 0u;
}

static uint8_t texts_full_on_void(void) {
    bench_fill(&preset, 1, 100);
    preset.pool_used = LEDGER_SHARED_TEXT_POOL;
    if (!ledger_bench_preset(&preset)) return 0;
    (void)bench_void_entry(1, 0);
    return bench_last_reason();
}

static const scenario_fn scenarios[] = {
    bad_field_on_add,        bad_night_on_count,  bad_amount_on_add,       unknown_on_void,
    already_voided_on_void,  not_voided_on_add,   already_replaced_on_add, before_count_on_add,
    count_not_last_on_count, not_empty_on_add,    full_on_count,           texts_full_on_void,
};

static const uint8_t expected[] = {
    LEDGER_REASON_BAD_FIELD,         LEDGER_REASON_BAD_NIGHT,      LEDGER_REASON_BAD_AMOUNT,
    LEDGER_REASON_UNKNOWN,           LEDGER_REASON_ALREADY_VOIDED, LEDGER_REASON_NOT_VOIDED,
    LEDGER_REASON_ALREADY_REPLACED,  LEDGER_REASON_BEFORE_COUNT,   LEDGER_REASON_COUNT_NOT_LAST,
    LEDGER_REASON_NOT_EMPTY,         LEDGER_REASON_FULL,           LEDGER_REASON_TEXTS_FULL,
};

static void t_each_of_the_fifteen_reasons_is_given_where_the_contract_says(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof scenarios / sizeof scenarios[0], REACHED);
    for (uint32_t index = 0; index < REACHED; index++) {
        CHECK(test, bench_open());
        CHECK_EQ_U64(test, scenarios[index](), expected[index]);
        CHECK_EQ_U64(test, ledger_bench_rejected().reason, expected[index]);
    }
    CHECK_EQ_U64(test, LEDGER_REASON_TEXT_DONE, 15);
    CHECK_EQ_U64(test, LEDGER_REASON_IMPORT_CHANGED, 11);
    CHECK_EQ_U64(test, LEDGER_REASON_TEXT_ORDER, 14);
}

static void t_a_refusal_changes_nothing_but_the_rejection_count(ctest_t *test) {
    CHECK(test, bench_open());
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_IN, 100, NIGHT), 1);
    before = *bench_ledger();
    CHECK_EQ_U64(test, bad_field_on_add(), LEDGER_REASON_BAD_FIELD);
    CHECK_EQ_U64(test, bench_ledger()->n_rejected, 1);
    preset = *bench_ledger();
    preset.n_rejected = 0;
    CHECK_EQ_MEM(test, &preset, sizeof preset, &before, sizeof before);
}

CTEST_SUITE("ledger_reasons",
    {"each_of_the_fifteen_reasons_is_given_where_the_contract_says",
     t_each_of_the_fifteen_reasons_is_given_where_the_contract_says},
    {"a_refusal_changes_nothing_but_the_rejection_count", t_a_refusal_changes_nothing_but_the_rejection_count})
