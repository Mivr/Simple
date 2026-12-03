#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_ledger_shared/tests/ledger_bench.h"

enum { NIGHT = SCENE_NIGHT };

static void t_a_refused_step_still_copies_the_fact(ctest_t *test) {
    ledger_scene_entry given = ledger_scene_given(LEDGER_SHARED_OUT, 1850, NIGHT);
    ledger_scene_count counted = ledger_scene_count_given(NIGHT, 5000);
    CHECK(test, ledger_bench_open());
    ledger_bench_refusing(true);
    CHECK_EQ_I64(test, ledger_bench_entry_step(&given), EVTEST_REFUSED);
    CHECK(test, money_ledger_shared_entry(ledger_bench_ledger(), 1) != NULL);
    CHECK_EQ_I64(test, ledger_bench_step(ledger_scene_void_fact(1, 1, "wrong till")), EVTEST_REFUSED);
    CHECK(test, money_ledger_shared_void_of(ledger_bench_ledger(), 1) != NULL);
    CHECK_EQ_I64(test, ledger_bench_step(ledger_scene_count_fact(1, &counted)), EVTEST_REFUSED);
    CHECK(test, money_ledger_shared_count_of(ledger_bench_ledger(), 1) != NULL);
    CHECK_EQ_I64(test, ledger_bench_step(ledger_scene_rejected_fact()), EVTEST_REFUSED);
    CHECK_EQ_U64(test, ledger_bench_ledger()->n_rejected, 1);
    CHECK_EQ_U64(test, ledger_bench_ledger()->n_entries, 1);
    CHECK_EQ_U64(test, ledger_bench_ledger()->n_voids, 1);
    CHECK_EQ_U64(test, ledger_bench_ledger()->n_counts, 1);
    CHECK(test, ledger_scene_text_is(money_ledger_shared_void_reason(ledger_bench_ledger(), 1), "wrong till"));
}

static void play_two_entries(bool refuse_second) {
    ledger_scene_entry given = ledger_scene_given(LEDGER_SHARED_IN, 3000, NIGHT);
    given.note = "float for the night";
    ledger_bench_open();
    ledger_bench_entry(&given);
    ledger_bench_refusing(refuse_second);
    given.amount_cents = 450;
    ledger_bench_entry_step(&given);
}

static void t_a_refused_step_changes_only_what_the_fact_carries(ctest_t *test) {
    static money_ledger_shared_ledger refused;
    play_two_entries(true);
    memcpy(&refused, ledger_bench_ledger(), sizeof refused);
    play_two_entries(false);
    CHECK_EQ_MEM(test, ledger_bench_ledger(), sizeof refused, &refused, sizeof refused);
    CHECK_EQ_U64(test, refused.n_entries, 2);
}

static void t_a_step_that_is_not_refused_copies_the_fact(ctest_t *test) {
    ledger_scene_entry given = ledger_scene_given(LEDGER_SHARED_IN, 3000, NIGHT);
    ledger_scene_count counted = ledger_scene_count_given(NIGHT, 3000);
    CHECK(test, ledger_bench_open());
    CHECK_EQ_I64(test, ledger_bench_entry_step(&given), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_step(ledger_scene_void_fact(1, 1, "again")), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_step(ledger_scene_count_fact(1, &counted)), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_step(ledger_scene_rejected_fact()), EVTEST_OK);
    CHECK_EQ_U64(test, ledger_bench_ledger()->n_entries, 1);
    CHECK_EQ_U64(test, ledger_bench_ledger()->n_voids, 1);
    CHECK_EQ_U64(test, ledger_bench_ledger()->n_counts, 1);
    CHECK_EQ_U64(test, ledger_bench_ledger()->n_rejected, 1);
}

static void t_a_refused_step_leaves_a_state_that_refolds_the_same(ctest_t *test) {
    static money_ledger_shared_ledger kept;
    ledger_scene_entry given = ledger_scene_given(LEDGER_SHARED_IN, 3000, NIGHT);
    CHECK(test, ledger_bench_open());
    ledger_bench_refusing(true);
    CHECK_EQ_I64(test, ledger_bench_entry_step(&given), EVTEST_REFUSED);
    memcpy(&kept, ledger_bench_ledger(), sizeof kept);
    CHECK_EQ_I64(test, evtest_kit_refold(ledger_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, ledger_bench_ledger(), sizeof kept, &kept, sizeof kept);
}

CTEST_SUITE("ledger_refused",
    {"a_refused_step_still_copies_the_fact", t_a_refused_step_still_copies_the_fact},
    {"a_refused_step_changes_only_what_the_fact_carries", t_a_refused_step_changes_only_what_the_fact_carries},
    {"a_step_that_is_not_refused_copies_the_fact", t_a_step_that_is_not_refused_copies_the_fact},
    {"a_refused_step_leaves_a_state_that_refolds_the_same", t_a_refused_step_leaves_a_state_that_refolds_the_same})
