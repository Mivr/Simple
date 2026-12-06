#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_ledger_shared/tests/ledger_model_check.h"
#include "systems/money/shared/money_ledger_shared/tests/ledger_scene.h"

enum { FIRST_NIGHT = 20800, NIGHTS = 24, STEPS = 2600, CHECK_EVERY = 130, SHAPES = 13 };

typedef struct shape {
    uint8_t direction;
    uint8_t kind;
    uint8_t category;
    uint8_t till;
} shape;

static const shape shapes[SHAPES] = {
    {LEDGER_SHARED_IN, LEDGER_SHARED_KIND_INCOME, LEDGER_SHARED_CATEGORY_OPERATIONS, LEDGER_SHARED_TILL_NONE},
    {LEDGER_SHARED_IN, LEDGER_SHARED_KIND_INCOME, LEDGER_SHARED_CATEGORY_OPERATIONS, LEDGER_SHARED_TILL_BAR},
    {LEDGER_SHARED_IN, LEDGER_SHARED_KIND_INCOME, LEDGER_SHARED_CATEGORY_OPERATIONS, LEDGER_SHARED_TILL_BOTH},
    {LEDGER_SHARED_IN, LEDGER_SHARED_KIND_INCOME, LEDGER_SHARED_CATEGORY_OPERATIONS, LEDGER_SHARED_TILL_DOOR},
    {LEDGER_SHARED_IN, LEDGER_SHARED_KIND_CORRECTION, LEDGER_SHARED_CATEGORY_COUNT_RECONCILIATION, LEDGER_SHARED_TILL_NONE},
    {LEDGER_SHARED_IN, LEDGER_SHARED_KIND_TRANSFER, LEDGER_SHARED_CATEGORY_PASS_THROUGH, LEDGER_SHARED_TILL_NONE},
    {LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_EXPENSE, LEDGER_SHARED_CATEGORY_SUPPLIES, LEDGER_SHARED_TILL_NONE},
    {LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_EXPENSE, LEDGER_SHARED_CATEGORY_OPERATIONS, LEDGER_SHARED_TILL_NONE},
    {LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_EXPENSE, LEDGER_SHARED_CATEGORY_TRANSPORT_WASTE, LEDGER_SHARED_TILL_NONE},
    {LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_REFUND, LEDGER_SHARED_CATEGORY_OPERATIONS, LEDGER_SHARED_TILL_NONE},
    {LEDGER_SHARED_IN, LEDGER_SHARED_KIND_TRANSFER, LEDGER_SHARED_CATEGORY_OWNER_TRANSFER, LEDGER_SHARED_TILL_NONE},
    {LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_TRANSFER, LEDGER_SHARED_CATEGORY_STAFF_ADVANCE, LEDGER_SHARED_TILL_NONE},
    {LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_CORRECTION, LEDGER_SHARED_CATEGORY_COUNT_RECONCILIATION, LEDGER_SHARED_TILL_NONE},
};

static const char *const notes[] = {NULL, "", "float", "crates of lemons and a long delivery note", "x"};

static money_ledger_shared_ledger book;
static model expected;
static uint64_t random_state;
static unsigned step_number;
static unsigned mismatches;

static uint32_t next_random(uint32_t below) {
    random_state ^= random_state << 13;
    random_state ^= random_state >> 7;
    random_state ^= random_state << 17;
    return below == 0 ? 0 : (uint32_t)(random_state % below);
}

static void apply(const ledger_scene_fact *fact) {
    model_input whole = {.time_us = SCENE_TIME_US, .tail = fact->bytes, .tail_length = fact->length};
    ledger_scene_deliver(&book, SCENE_TIME_US, fact);
    if (!model_fact(&expected, fact->kind, &whole)) mismatches++;
}

static int32_t today(void) {
    return FIRST_NIGHT + (int32_t)(step_number * NIGHTS / STEPS);
}

static int32_t recent_night(void) {
    int32_t night = today() - (int32_t)next_random(4);
    return night < FIRST_NIGHT ? FIRST_NIGHT : night;
}

static void step_entry(void) {
    const shape *held = &shapes[next_random(SHAPES)];
    ledger_scene_entry given = ledger_scene_typed(held->direction, held->kind, held->category, 1 + (int32_t)next_random(50000));
    given.till = held->till;
    given.night = recent_night();
    given.note = notes[next_random(5)];
    if (next_random(4) == 0) given.flags = LEDGER_SHARED_FLAG_BEFORE_COUNT;
    if (next_random(10) == 0) given.flags |= LEDGER_SHARED_FLAG_IMPORTED | LEDGER_SHARED_FLAG_PROVISIONAL;
    if (given.flags >= LEDGER_SHARED_FLAG_IMPORTED) given.import_key = 1 + next_random(3);
    if (next_random(8) == 0 && expected.n_entries > 0) given.replaces = 1 + next_random(expected.n_entries);
    apply(ledger_scene_entry_fact(expected.n_entries + 1u, &given));
}

static void step_void(void) {
    uint32_t entry = expected.n_entries == 0 ? 1 : 1 + next_random(expected.n_entries);
    apply(ledger_scene_void_flagged_fact(expected.n_voids + 1u, entry, "typo", (uint8_t)next_random(2) * LEDGER_SHARED_FLAG_BEFORE_COUNT));
}

static void step_count(void) {
    ledger_scene_count given = ledger_scene_count_given(today(), (int32_t)next_random(3000000));
    given.note = notes[next_random(5)];
    if (next_random(2) == 0) given.correction_entry = expected.n_entries + 1u;
    if (next_random(6) == 0) given.flags |= LEDGER_SHARED_COUNT_IMPORTED;
    if (given.flags >= LEDGER_SHARED_COUNT_IMPORTED) given.import_key = 1 + next_random(3);
    apply(ledger_scene_count_fact(expected.n_counts + 1u, &given));
    if (given.correction_entry != 0) {
        ledger_scene_entry fix = ledger_scene_typed(LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_CORRECTION,
                                                    LEDGER_SHARED_CATEGORY_COUNT_RECONCILIATION, 1 + (int32_t)next_random(500));
        fix.night = given.night;
        fix.flags = LEDGER_SHARED_FLAG_FROM_COUNT;
        apply(ledger_scene_entry_fact(given.correction_entry, &fix));
    }
}

static void step_noise(void) {
    ledger_scene_entry given = ledger_scene_given(LEDGER_SHARED_IN, 100, today());
    if (next_random(2) == 0) apply(ledger_scene_rejected_fact());
    else apply(ledger_scene_entry_fact(expected.n_entries + 2u + next_random(3), &given));
}

static void one_step(void) {
    uint32_t pick = next_random(100);
    if (pick < 70) step_entry();
    else if (pick < 82) step_void();
    else if (pick < 94) step_count();
    else step_noise();
}

static bool everything_matches(void) {
    if (!model_state_matches(&expected, &book) || !model_selectors_match(&expected, &book, today())) return false;
    if (!model_counts_match(&expected, &book) || !model_lookups_match(&expected, &book)) return false;
    if (!model_totals_match(&expected, &book, INT32_MIN, INT32_MAX)) return false;
    if (!model_totals_match(&expected, &book, FIRST_NIGHT + 3, FIRST_NIGHT + 9)) return false;
    return model_text_selectors_match(&expected, &book);
}

static void run_history(uint64_t seed, unsigned steps) {
    random_state = seed;
    ledger_scene_reset(&book);
    model_reset(&expected);
    for (step_number = 0; step_number < steps; step_number++) {
        one_step();
        if (step_number % CHECK_EVERY == 0 && !everything_matches()) mismatches++;
    }
}

static void t_a_long_random_history_matches_the_independent_model(ctest_t *test) {
    run_history(0x9E3779B97F4A7C15ull, STEPS);
    CHECK_EQ_U64(test, mismatches, 0);
    CHECK(test, everything_matches());
    CHECK(test, expected.n_entries > 1000);
    CHECK(test, expected.n_counts > 100);
    CHECK(test, expected.n_voids > 100);
}

static void t_the_same_history_folded_twice_gives_the_same_bytes(ctest_t *test) {
    static money_ledger_shared_ledger twin;
    run_history(0x2545F4914F6CDD1Dull, STEPS / 2u);
    memcpy(&twin, &book, sizeof twin);
    run_history(0x2545F4914F6CDD1Dull, STEPS / 2u);
    CHECK_EQ_MEM(test, &book, sizeof twin, &twin, sizeof twin);
    CHECK_EQ_U64(test, mismatches, 0);
}

CTEST_SUITE("ledger_property",
    {"a_long_random_history_matches_the_independent_model", t_a_long_random_history_matches_the_independent_model},
    {"the_same_history_folded_twice_gives_the_same_bytes", t_the_same_history_folded_twice_gives_the_same_bytes})
