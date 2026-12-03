#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/endpoints/tests/endpoints_bench.h"
#include "lib/mod/endpoints/tests/endpoints_rows.h"
#include "lib/mod/endpoints/tests/endpoints_twin.h"

enum { GENERATED_ROWS = 400, ROW_BYTES = 8, VIEW_ROWS = 120, OTHER_SYSTEM = 9 };

static bench_record record;
static endpoints_state expected;
static endpoints_state first_run;
static uint64_t seed;

static void next_bytes(uint8_t *bytes) {
    for (uint32_t index = 0; index < ROW_BYTES; index++) {
        seed = seed * 6364136223846793005ull + 1442695040888963407ull;
        bytes[index] = (uint8_t)(seed >> 56);
    }
}

static bool verdict_is(const endpoints_decision *decision) {
    endpoints_verdict verdict;
    if (!decision->answered) return endpoints_bench_outputs() == 0;
    if (endpoints_bench_outputs() != 1 || !endpoints_bench_verdict(0, &verdict)) return false;
    return verdict.verdict == decision->verdict && verdict.generation == decision->generation &&
           verdict.row == record.row.row && verdict.row_kind == record.row.row_kind &&
           memcmp(verdict.hash, record.row.hash, ENDPOINTS_HASH_BYTES) == 0;
}

static bool handler_and_fold_agree(void) {
    endpoints_decision decision;
    endpoints_input input = {.row = &record.row, .tail = record.wire, .tail_bytes = record.row.wire_bytes};
    memcpy(&expected, endpoints_bench_state(), sizeof expected);
    if (!endpoints_decide(&expected, &input, &decision)) return false;
    endpoints_apply(&expected, &decision);
    if (endpoints_bench_take(BENCH_DELIVER, &record, record.row.wire_bytes, true) != EVTEST_OK) return false;
    if (!verdict_is(&decision)) return false;
    if (endpoints_bench_take(BENCH_FOLD, &record, record.row.wire_bytes, true) != EVTEST_OK) return false;
    return memcmp(&expected, endpoints_bench_state(), sizeof expected) == 0;
}

static void t_the_fold_and_the_handler_agree_on_every_row(ctest_t *test) {
    uint8_t bytes[ROW_BYTES];
    uint32_t agreed = 0;
    seed = 17;
    CHECK(test, endpoints_bench_open_front());
    for (uint32_t index = 0; index < GENERATED_ROWS; index++) {
        next_bytes(bytes);
        rows_generated(&record, bytes);
        agreed += handler_and_fold_agree() ? 1u : 0u;
    }
    CHECK_EQ_U64(test, agreed, GENERATED_ROWS);
    CHECK(test, endpoints_bench_state()->menu.generation > 10);
    CHECK(test, endpoints_bench_texts_sound(endpoints_bench_state()));
}

static bool verdict_matches_change(const endpoints_verdict *verdict) {
    const endpoints_state *state = endpoints_bench_state();
    bool changed = memcmp(&expected, state, sizeof expected) != 0;
    if (verdict->generation != state->menu.generation) return false;
    if (verdict->verdict != ENDPOINTS_ACCEPTED) return !changed;
    return changed == (verdict->generation != expected.menu.generation);
}

static void t_the_fold_and_the_verdict_agree_on_every_row(ctest_t *test) {
    uint8_t bytes[ROW_BYTES];
    endpoints_verdict verdict;
    uint32_t agreed = 0;
    seed = 29;
    CHECK(test, twin_open_front());
    for (uint32_t index = 0; index < GENERATED_ROWS; index++) {
        next_bytes(bytes);
        rows_generated(&record, bytes);
        memcpy(&expected, endpoints_bench_state(), sizeof expected);
        if (twin_step(&record) == TWIN_MISMATCH) continue;
        if (endpoints_bench_outputs() == 0) {
            agreed += expected.menu.generation == endpoints_bench_state()->menu.generation ? 1u : 0u;
            continue;
        }
        agreed += endpoints_bench_verdict(0, &verdict) && verdict_matches_change(&verdict) ? 1u : 0u;
    }
    CHECK_EQ_U64(test, agreed, GENERATED_ROWS);
}

static void fold_generated(uint64_t start) {
    uint8_t bytes[ROW_BYTES];
    seed = start;
    for (uint32_t index = 0; index < VIEW_ROWS; index++) {
        next_bytes(bytes);
        rows_generated(&record, bytes);
        (void)endpoints_bench_take(BENCH_FOLD, &record, record.row.wire_bytes, true);
    }
}

static void t_the_fold_gives_the_same_state_in_a_bench_of_another_system(ctest_t *test) {
    CHECK(test, endpoints_bench_open(endpoints_bench_front(), BENCH_FRONT_SYSTEM));
    fold_generated(41);
    memcpy(&first_run, endpoints_bench_state(), sizeof first_run);
    CHECK(test, first_run.menu.generation > 5);
    CHECK(test, endpoints_bench_open(endpoints_bench_front(), OTHER_SYSTEM));
    fold_generated(41);
    CHECK(test, memcmp(&first_run, endpoints_bench_state(), sizeof first_run) == 0);
}

CTEST_SUITE("endpoints_agree",
            {"the_fold_and_the_handler_agree_on_every_row", t_the_fold_and_the_handler_agree_on_every_row},
            {"the_fold_and_the_verdict_agree_on_every_row", t_the_fold_and_the_verdict_agree_on_every_row},
            {"the_fold_gives_the_same_state_in_a_bench_of_another_system",
             t_the_fold_gives_the_same_state_in_a_bench_of_another_system})
