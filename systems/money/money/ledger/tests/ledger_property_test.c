#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ledger/tests/ledger_bench.h"
#include "systems/money/money/ledger/tests/ledger_model.h"

enum { FIRST_NIGHT = 20800, NIGHTS = 24, KIT_STEPS = 1500, DIRECT_STEPS = 2600, IMPORT_KEYS = 12 };

typedef struct shape {
    uint8_t direction;
    uint8_t kind;
    uint8_t category;
    uint8_t till;
} shape;

static const shape shapes[] = {
    {LEDGER_SHARED_IN, LEDGER_SHARED_KIND_INCOME, LEDGER_SHARED_CATEGORY_OPERATIONS, LEDGER_SHARED_TILL_NONE},
    {LEDGER_SHARED_IN, LEDGER_SHARED_KIND_INCOME, LEDGER_SHARED_CATEGORY_OPERATIONS, LEDGER_SHARED_TILL_BAR},
    {LEDGER_SHARED_IN, LEDGER_SHARED_KIND_INCOME, LEDGER_SHARED_CATEGORY_OPERATIONS, LEDGER_SHARED_TILL_BOTH},
    {LEDGER_SHARED_IN, LEDGER_SHARED_KIND_CORRECTION, LEDGER_SHARED_CATEGORY_COUNT_RECONCILIATION,
     LEDGER_SHARED_TILL_NONE},
    {LEDGER_SHARED_IN, LEDGER_SHARED_KIND_TRANSFER, LEDGER_SHARED_CATEGORY_PASS_THROUGH, LEDGER_SHARED_TILL_NONE},
    {LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_EXPENSE, LEDGER_SHARED_CATEGORY_SUPPLIES, LEDGER_SHARED_TILL_NONE},
    {LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_EXPENSE, LEDGER_SHARED_CATEGORY_TRANSPORT_WASTE, LEDGER_SHARED_TILL_NONE},
    {LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_REFUND, LEDGER_SHARED_CATEGORY_OPERATIONS, LEDGER_SHARED_TILL_NONE},
    {LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_TRANSFER, LEDGER_SHARED_CATEGORY_STAFF_ADVANCE, LEDGER_SHARED_TILL_NONE},
    {LEDGER_SHARED_IN, LEDGER_SHARED_KIND_OPENING, LEDGER_SHARED_CATEGORY_OPERATIONS, LEDGER_SHARED_TILL_NONE},
};

static const char *const texts[] = {"", "Invented Supplier", "\xd0\x94\xd0\xbe\xd1\x81\xd1\x82\xd0\xb0\xd0\xb2\xd0\xba\xd0\xb0",
                                    "half \xd0", "two crates of tonic water"};

enum { SHAPES = sizeof shapes / sizeof shapes[0], TEXTS = sizeof texts / sizeof texts[0] };

static model_output predicted;
static bench_record request;
static bench_record seen;
static money_ledger_shared_ledger kept;
static uint64_t random_state;
static uint32_t step_number;
static uint32_t steps_total;
static uint32_t mismatches;
static uint32_t changed;

static uint32_t next_random(uint32_t below) {
    random_state ^= random_state << 13;
    random_state ^= random_state >> 7;
    random_state ^= random_state << 17;
    return below == 0u ? 0u : (uint32_t)(random_state % below);
}

static int32_t recent_night(void) {
    int32_t night = FIRST_NIGHT + (int32_t)(step_number * NIGHTS / steps_total) - (int32_t)next_random(4);
    return night < FIRST_NIGHT ? FIRST_NIGHT : night;
}

static bench_entry random_entry(void) {
    const shape *picked = &shapes[next_random(SHAPES)];
    bench_entry entry = bench_typed(picked->direction, picked->kind, picked->category, 1 + (int32_t)next_random(50000));
    entry.add.night = recent_night();
    entry.add.till = picked->till;
    entry.counterparty = texts[next_random(3)];
    entry.note = texts[next_random(TEXTS)];
    if (next_random(4) == 0u) entry.add.flags = LEDGER_SHARED_FLAG_BEFORE_COUNT;
    if (next_random(8) == 0u) entry.add.replaces = 1u + next_random(bench_ledger()->n_entries + 1u);
    return entry;
}

static void build_void(void) {
    bench_void voiding = bench_voiding(1u + next_random(bench_ledger()->n_entries + 1u), "entered twice");
    voiding.voiding.flags = next_random(2) == 0u ? LEDGER_SHARED_FLAG_BEFORE_COUNT : 0u;
    bench_void_record(&voiding, &request);
}

static void build_count(void) {
    int64_t near = money_ledger_shared_balance(bench_ledger()) + (int64_t)next_random(4001) - 2000;
    bench_count count = bench_counting(next_random(4) == 0u ? recent_night() : recent_night() + 3, 0, next_random(3) != 0u);
    count.count.counted_cents = near < 0 ? 0 : (int32_t)(near > LEDGER_SHARED_COUNT_MAX_CENTS ? LEDGER_SHARED_COUNT_MAX_CENTS : near);
    if (count.count.night > FIRST_NIGHT + NIGHTS) count.count.night = FIRST_NIGHT + NIGHTS;
    count.note = texts[next_random(TEXTS)];
    if (next_random(5) == 0u) {
        count.count.flags |= LEDGER_SHARED_COUNT_HAS_PIECES;
        count.count.coins_cents = count.count.counted_cents;
    }
    bench_count_record(&count, &request);
}

static void import_row(void) {
    bench_entry entry = random_entry();
    entry.add.flags = 0;
    entry.add.replaces = 0;
    if (entry.add.kind != LEDGER_SHARED_KIND_OPENING) (void)bench_import(&entry, 1u + next_random(IMPORT_KEYS));
}

static bool outputs_match(void) {
    if (ledger_bench_outputs() != predicted.count) return false;
    for (uint32_t index = 0; index < predicted.count; index++) {
        const bench_record *expected = &predicted.record[index];
        if (!bench_output_at(index, &seen) || seen.kind != expected->kind || seen.length != expected->length) return false;
        if (memcmp(seen.bytes, expected->bytes, seen.length) != 0) return false;
    }
    return true;
}

static void send_request(void) {
    model_handle(bench_ledger(), &request, bench_time_of(FIRST_NIGHT + NIGHTS), &predicted);
    if (ledger_bench_send(&request) != EVTEST_OK || !outputs_match()) mismatches++;
    if (predicted.count > 0u && predicted.record[predicted.count - 1u].kind == MONEY_ANSWERED_CASH_WRITE &&
        predicted.record[0].kind != MONEY_LEDGER_REJECTED) {
        changed++;
    }
}

static void run_steps(uint64_t seed, uint32_t steps) {
    random_state = seed;
    steps_total = steps;
    mismatches = 0;
    changed = 0;
    ledger_bench_at(bench_time_of(FIRST_NIGHT + NIGHTS));
    for (step_number = 0; step_number < steps; step_number++) {
        uint32_t choice = next_random(100);
        bench_entry entry;
        if (choice >= 85u) {
            import_row();
            continue;
        }
        entry = random_entry();
        bench_entry_record(&entry, &request);
        if (choice >= 50u) build_void();
        if (choice >= 70u) build_count();
        send_request();
    }
}

static void t_a_long_mixed_sequence_matches_the_live_entries(ctest_t *test) {
    CHECK(test, bench_open());
    run_steps(0x9E3779B97F4A7C15u, KIT_STEPS);
    CHECK_EQ_U64(test, mismatches, 0);
    CHECK(test, changed > 300u);
    CHECK(test, bench_ledger()->n_entries > 300u);
    CHECK(test, bench_ledger()->n_counts > 60u);
    CHECK(test, bench_ledger()->n_voids > 80u);
    CHECK(test, bench_ledger()->n_rejected > 500u);
    kept = *bench_ledger();
    CHECK_EQ_I64(test, evtest_kit_refold(money_ledger_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, bench_ledger(), sizeof kept, &kept, sizeof kept);
}

static void t_another_seed_matches_too_when_handled_directly(ctest_t *test) {
    CHECK(test, ledger_bench_open_direct());
    run_steps(0x243F6A8885A308D3u, DIRECT_STEPS);
    CHECK_EQ_U64(test, mismatches, 0);
    CHECK(test, changed > 450u);
    CHECK(test, bench_ledger()->n_entries > 500u);
    CHECK(test, bench_ledger()->n_counts > 60u);
    CHECK(test, bench_ledger()->n_voids > 150u);
}

CTEST_SUITE("ledger_property",
    {"a_long_mixed_sequence_matches_the_live_entries", t_a_long_mixed_sequence_matches_the_live_entries},
    {"another_seed_matches_too_when_handled_directly", t_another_seed_matches_too_when_handled_directly})
