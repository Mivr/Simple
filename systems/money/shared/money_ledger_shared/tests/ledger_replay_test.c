#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_ledger_shared/tests/ledger_bench.h"

enum { NIGHT = SCENE_NIGHT, LOG_CAP = 16 };

static money_ledger_shared_ledger book;
static money_ledger_shared_ledger twin;
static ledger_scene_fact log_facts[LOG_CAP];
static uint32_t log_size;

static void keep(const ledger_scene_fact *fact) {
    if (log_size < LOG_CAP) log_facts[log_size++] = *fact;
}

static void keep_entry(uint32_t number, uint8_t direction, int32_t amount_cents, int32_t night) {
    ledger_scene_entry given = ledger_scene_given(direction, amount_cents, night);
    given.note = "a note";
    keep(ledger_scene_entry_fact(number, &given));
}

static void build_the_log(void) {
    ledger_scene_count counted = ledger_scene_count_given(NIGHT + 1, 164930);
    log_size = 0;
    keep_entry(1, LEDGER_SHARED_IN, 100000, NIGHT);
    keep_entry(2, LEDGER_SHARED_OUT, 8000, NIGHT);
    keep(ledger_scene_void_fact(1, 2, "typo"));
    keep_entry(3, LEDGER_SHARED_OUT, 6000, NIGHT + 1);
    counted.correction_entry = 4;
    counted.note = "evening count";
    keep(ledger_scene_count_fact(1, &counted));
    keep_entry(4, LEDGER_SHARED_OUT, 450, NIGHT + 1);
    keep(ledger_scene_rejected_fact());
    keep_entry(5, LEDGER_SHARED_IN, 20000, NIGHT + 2);
}

static void play(money_ledger_shared_ledger *ledger) {
    for (uint32_t index = 0; index < log_size; index++) ledger_scene_deliver(ledger, SCENE_TIME_US, &log_facts[index]);
}

static void t_a_mixed_history_replays_into_zeroed_states_byte_for_byte(ctest_t *test) {
    build_the_log();
    ledger_scene_reset(&book);
    ledger_scene_reset(&twin);
    play(&book);
    play(&twin);
    CHECK_EQ_MEM(test, &book, sizeof twin, &twin, sizeof twin);
    CHECK_EQ_U64(test, book.n_entries, 5);
    CHECK_EQ_U64(test, book.n_counts, 1);
    CHECK_EQ_U64(test, book.n_voids, 1);
    CHECK_EQ_U64(test, book.n_rejected, 1);
}

static void t_every_fact_applied_twice_in_a_row_equals_once(ctest_t *test) {
    build_the_log();
    ledger_scene_reset(&book);
    ledger_scene_reset(&twin);
    play(&twin);
    for (uint32_t index = 0; index < log_size; index++) {
        ledger_scene_deliver(&book, SCENE_TIME_US, &log_facts[index]);
        ledger_scene_deliver(&book, SCENE_TIME_US, &log_facts[index]);
    }
    twin.n_rejected += 1;
    CHECK_EQ_MEM(test, &book, sizeof twin, &twin, sizeof twin);
}

static void t_the_whole_log_folded_again_changes_only_the_rejection_count(ctest_t *test) {
    build_the_log();
    ledger_scene_reset(&book);
    play(&book);
    memcpy(&twin, &book, sizeof twin);
    play(&book);
    twin.n_rejected += 1;
    CHECK_EQ_MEM(test, &book, sizeof twin, &twin, sizeof twin);
}

static void t_the_kit_refold_gives_the_state_the_deliveries_gave(ctest_t *test) {
    static money_ledger_shared_ledger kept;
    build_the_log();
    CHECK(test, ledger_bench_open());
    for (uint32_t index = 0; index < log_size; index++) CHECK_EQ_I64(test, ledger_bench_fold(&log_facts[index], true), EVTEST_OK);
    memcpy(&kept, ledger_bench_ledger(), sizeof kept);
    CHECK_EQ_I64(test, evtest_kit_refold(ledger_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, ledger_bench_ledger(), sizeof kept, &kept, sizeof kept);
    CHECK_EQ_U64(test, kept.n_entries, 5);
}

static void t_a_replayed_history_has_the_old_order_and_balances(ctest_t *test) {
    build_the_log();
    ledger_scene_reset(&book);
    play(&book);
    CHECK_EQ_STR(test, ledger_scene_order(&book), "e1 e2 e3 c1 e4 e5");
    CHECK_EQ_I64(test, money_ledger_shared_balance(&book), 100000 - 6000 - 450 + 20000);
    CHECK_EQ_I64(test, money_ledger_shared_balance_after(&book, NIGHT), 100000);
    CHECK_EQ_U64(test, money_ledger_shared_corrected_count(&book, 4), 1);
}

CTEST_SUITE("ledger_replay",
    {"a_mixed_history_replays_into_zeroed_states_byte_for_byte", t_a_mixed_history_replays_into_zeroed_states_byte_for_byte},
    {"every_fact_applied_twice_in_a_row_equals_once", t_every_fact_applied_twice_in_a_row_equals_once},
    {"the_whole_log_folded_again_changes_only_the_rejection_count",
     t_the_whole_log_folded_again_changes_only_the_rejection_count},
    {"the_kit_refold_gives_the_state_the_deliveries_gave", t_the_kit_refold_gives_the_state_the_deliveries_gave},
    {"a_replayed_history_has_the_old_order_and_balances", t_a_replayed_history_has_the_old_order_and_balances})
