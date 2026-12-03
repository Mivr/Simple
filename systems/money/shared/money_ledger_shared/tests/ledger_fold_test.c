#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_ledger_shared/tests/ledger_bench.h"

enum { NIGHT = SCENE_NIGHT };

static void t_an_entry_added_fact_stores_the_entry(ctest_t *test) {
    const money_ledger_shared_record *record;
    ledger_scene_entry given = ledger_scene_given(LEDGER_SHARED_OUT, 1850, NIGHT);
    CHECK(test, ledger_bench_open());
    given.note = "Crates of lemons";
    CHECK_EQ_I64(test, ledger_bench_entry(&given), EVTEST_OK);
    record = money_ledger_shared_entry(ledger_bench_ledger(), 1);
    CHECK(test, record != NULL);
    CHECK_EQ_I64(test, record->night, NIGHT);
    CHECK_EQ_I64(test, record->amount_cents, 1850);
    CHECK_EQ_U64(test, record->recorded_by, SCENE_PERSON);
    CHECK_EQ_U64(test, record->recorded_utc, 7);
    CHECK_EQ_U64(test, record->direction, LEDGER_SHARED_OUT);
    CHECK_EQ_U64(test, record->kind, LEDGER_SHARED_KIND_EXPENSE);
    CHECK_EQ_U64(test, record->reserved[0] | record->reserved[1] | record->reserved[2], 0);
    CHECK_EQ_U64(test, ledger_bench_ledger()->n_entries, 1);
    CHECK_EQ_U64(test, ledger_bench_ledger()->n_rejected, 0);
}

static void t_an_entry_added_fact_keeps_its_texts(ctest_t *test) {
    ledger_scene_entry given = ledger_scene_given(LEDGER_SHARED_OUT, 1850, NIGHT);
    CHECK(test, ledger_bench_open());
    given.note = "Crates of lemons";
    CHECK_EQ_I64(test, ledger_bench_entry(&given), EVTEST_OK);
    CHECK(test, ledger_scene_text_is(money_ledger_shared_counterparty(ledger_bench_ledger(), 1), "Lemon Stall"));
    CHECK(test, ledger_scene_text_is(money_ledger_shared_note(ledger_bench_ledger(), 1), "Crates of lemons"));
    CHECK(test, money_ledger_shared_note_complete(ledger_bench_ledger(), 1));
    CHECK(test, !money_ledger_shared_note_missing(ledger_bench_ledger(), 1));
    CHECK_EQ_U64(test, money_ledger_shared_note_len(ledger_bench_ledger(), 1), 16);
}

static void t_the_head_time_gives_the_recorded_time_in_seconds(ctest_t *test) {
    ledger_scene_entry given = ledger_scene_given(LEDGER_SHARED_IN, 100, NIGHT);
    CHECK(test, ledger_bench_open());
    ledger_bench_time(12345678);
    CHECK_EQ_I64(test, ledger_bench_entry(&given), EVTEST_OK);
    CHECK_EQ_I64(test, money_ledger_shared_entry(ledger_bench_ledger(), 1)->recorded_utc, 12);
    ledger_bench_time(INT64_MIN);
    CHECK_EQ_I64(test, ledger_bench_entry(&given), EVTEST_OK);
    CHECK_EQ_I64(test, money_ledger_shared_entry(ledger_bench_ledger(), 2)->recorded_utc, 0);
}

static void t_an_entry_voided_fact_voids_the_entry(ctest_t *test) {
    const money_ledger_shared_void *voiding;
    ledger_scene_entry given = ledger_scene_given(LEDGER_SHARED_OUT, 1850, NIGHT);
    CHECK(test, ledger_bench_open());
    CHECK_EQ_I64(test, ledger_bench_entry(&given), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_void(1, "wrong till"), EVTEST_OK);
    voiding = money_ledger_shared_void_of(ledger_bench_ledger(), 1);
    CHECK(test, voiding != NULL);
    CHECK_EQ_U64(test, voiding->voided_by, SCENE_OTHER_PERSON);
    CHECK_EQ_U64(test, voiding->voided_utc, 7);
    CHECK(test, (money_ledger_shared_entry(ledger_bench_ledger(), 1)->flags & LEDGER_SHARED_FLAG_VOIDED) != 0);
    CHECK(test, ledger_scene_text_is(money_ledger_shared_void_reason(ledger_bench_ledger(), 1), "wrong till"));
    CHECK_EQ_I64(test, money_ledger_shared_balance(ledger_bench_ledger()), 0);
}

static void t_a_count_recorded_fact_stores_the_count(ctest_t *test) {
    const money_ledger_shared_count *count;
    ledger_scene_count given = ledger_scene_count_given(NIGHT, 164930);
    CHECK(test, ledger_bench_open());
    given.note = "drawer and safe";
    given.book_cents = 165380;
    CHECK_EQ_I64(test, ledger_bench_count(&given), EVTEST_OK);
    count = money_ledger_shared_count_of(ledger_bench_ledger(), 1);
    CHECK(test, count != NULL);
    CHECK_EQ_I64(test, count->counted_cents, 164930);
    CHECK_EQ_I64(test, count->book_cents, 165380);
    CHECK_EQ_U64(test, count->counted_utc, 7);
    CHECK_EQ_U64(test, count->note_len, 15);
    CHECK_EQ_U64(test, count->reserved[0] | count->reserved[5], 0);
    CHECK(test, ledger_scene_text_is(money_ledger_shared_count_note(ledger_bench_ledger(), 1), "drawer and safe"));
    CHECK(test, money_ledger_shared_count_note_complete(ledger_bench_ledger(), 1));
}

static void t_a_rejected_fact_is_counted_and_nothing_else_changes(ctest_t *test) {
    static money_ledger_shared_ledger before;
    const ledger_scene_fact *fact = ledger_scene_rejected_fact();
    CHECK(test, ledger_bench_open());
    before = *ledger_bench_ledger();
    CHECK_EQ_I64(test, ledger_bench_fold(fact, true), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_fold(fact, true), EVTEST_OK);
    before.n_rejected = 2;
    CHECK_EQ_MEM(test, ledger_bench_ledger(), sizeof before, &before, sizeof before);
}

static void t_a_replacement_entry_marks_the_voided_entry_replaced(ctest_t *test) {
    ledger_scene_entry given = ledger_scene_given(LEDGER_SHARED_OUT, 600, NIGHT);
    CHECK(test, ledger_bench_open());
    CHECK_EQ_I64(test, ledger_bench_entry(&given), EVTEST_OK);
    CHECK_EQ_I64(test, ledger_bench_void(1, "typo"), EVTEST_OK);
    given.replaces = 1;
    given.amount_cents = 700;
    CHECK_EQ_I64(test, ledger_bench_entry(&given), EVTEST_OK);
    CHECK_EQ_U64(test, money_ledger_shared_void_of(ledger_bench_ledger(), 1)->replaced_by, 2);
    CHECK_EQ_U64(test, money_ledger_shared_replaced_entry(ledger_bench_ledger(), 2), 1);
}

CTEST_SUITE("ledger_fold",
    {"an_entry_added_fact_stores_the_entry", t_an_entry_added_fact_stores_the_entry},
    {"an_entry_added_fact_keeps_its_texts", t_an_entry_added_fact_keeps_its_texts},
    {"the_head_time_gives_the_recorded_time_in_seconds", t_the_head_time_gives_the_recorded_time_in_seconds},
    {"an_entry_voided_fact_voids_the_entry", t_an_entry_voided_fact_voids_the_entry},
    {"a_count_recorded_fact_stores_the_count", t_a_count_recorded_fact_stores_the_count},
    {"a_rejected_fact_is_counted_and_nothing_else_changes", t_a_rejected_fact_is_counted_and_nothing_else_changes},
    {"a_replacement_entry_marks_the_voided_entry_replaced", t_a_replacement_entry_marks_the_voided_entry_replaced})
