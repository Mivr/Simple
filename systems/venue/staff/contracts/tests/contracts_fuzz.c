#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/staff/contracts/tests/contracts_fuzz.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { STORED_MAX = 12, STEP_MAX = 4 };

static staff_schedule_row tail_rows[FUZZ_STAGING + 1];

static void fold_stored(const uint8_t *seed) {
    unsigned char bytes[FUZZ_FACT_BYTES];
    uint16_t kind = 0;
    uint32_t len;
    if (seed[0] % 5u == 4) {
        kind = STAFF_CONTRACTS_PLANNED_SET;
        len = fuzz_stored_planned(seed, bytes);
    } else {
        len = fuzz_stored_fact(seed, &kind, bytes);
    }
    if (bench_fold_into(bench_book_to_change(), kind, bytes, len)) fuzz_model_fold(kind, bytes, len);
}

static void check_facts(void) {
    const bench_output *seen;
    uint32_t wanted = fuzz_wanted.fact_count + (fuzz_wanted.dropped ? 0u : 1u);
    fuzz_require(bench_count() == (fuzz_wanted.dropped ? 0u : wanted));
    for (uint32_t index = 0; index < fuzz_wanted.fact_count; index++) {
        seen = bench_output_at(index);
        fuzz_require(seen != NULL && seen->kind == fuzz_wanted.fact[index].kind);
        fuzz_require(seen->len == fuzz_wanted.fact[index].len);
        fuzz_require(memcmp(seen->bytes, fuzz_wanted.fact[index].bytes, seen->len) == 0);
    }
}

static void check_answer(void) {
    const bench_output *seen = bench_output_at(fuzz_wanted.fact_count);
    fuzz_require(seen != NULL && seen->kind == STAFF_ANSWERED_RECORDS && seen->len == sizeof fuzz_wanted.answer);
    fuzz_require(memcmp(seen->bytes, &fuzz_wanted.answer, sizeof fuzz_wanted.answer) == 0);
}

static void settle(void) {
    check_facts();
    if (!fuzz_wanted.dropped) check_answer();
    for (uint32_t index = 0; index < fuzz_wanted.fact_count; index++) {
        fuzz_model_fold(fuzz_wanted.fact[index].kind, fuzz_wanted.fact[index].bytes, fuzz_wanted.fact[index].len);
    }
    fuzz_require(fuzz_model_matches());
}

static void step_put(const uint8_t *seed) {
    staff_put_contract request = fuzz_put_request(seed);
    bench_payload payload = {&request, sizeof request, NULL, 0};
    fuzz_decide_put(&request);
    fuzz_require(bench_send_full(STAFF_CONTRACTS_PUT, &payload, bench_seconds(BENCH_NOW)) == EVTEST_OK);
    settle();
}

static void step_role(const uint8_t *seed) {
    staff_put_role request = fuzz_role_request(seed);
    bench_payload payload = {&request, sizeof request, NULL, 0};
    fuzz_decide_role(&request);
    fuzz_require(bench_send_full(STAFF_CONTRACTS_PUT_ROLE, &payload, bench_seconds(BENCH_NOW)) == EVTEST_OK);
    settle();
}

static void step_approve(const uint8_t *seed) {
    fuzz_tail tail = {.rows = tail_rows, .count = fuzz_approve_rows(seed, tail_rows)};
    staff_approve request = fuzz_approve_request(seed, &tail);
    int64_t time_us = fuzz_approve_time(seed, request.month_day);
    bench_payload payload = {&request, sizeof request, tail_rows, tail.count * (uint32_t)sizeof tail_rows[0]};
    fuzz_decide_approve(&request, &tail, time_us);
    fuzz_require(bench_send_full(STAFF_CONTRACTS_APPROVE, &payload, time_us) == EVTEST_OK);
    settle();
}

static void step(const uint8_t *seed) {
    unsigned selector = seed[0] % 8u;
    unsigned mode = seed[15] % 4u;
    if (mode < 2) bench_set_fast(true);
    else bench_set_direct(mode == 2);
    if (selector < 3) step_put(seed);
    else if (selector == 3) step_role(seed);
    else step_approve(seed);
}

static void run(const uint8_t *data, size_t count, size_t stored) {
    for (size_t index = 0; index < count; index++) {
        const uint8_t *seed = data + FUZZ_SETUP_BYTES + index * FUZZ_OP_BYTES;
        if (index < stored) {
            fold_stored(seed);
            fuzz_require(fuzz_model_matches());
        } else {
            step(seed);
        }
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static bool ready;
    size_t count;
    size_t stored;
    if (size < FUZZ_SETUP_BYTES) return 0;
    count = (size - FUZZ_SETUP_BYTES) / FUZZ_OP_BYTES;
    stored = data[0] % (STORED_MAX + 1u);
    if (!ready) ready = bench_scene();
    fuzz_require(ready);
    bench_clear_book();
    fuzz_model_reset();
    if (count > stored + STEP_MAX) count = stored + STEP_MAX;
    run(data, count, stored);
    return 0;
}
