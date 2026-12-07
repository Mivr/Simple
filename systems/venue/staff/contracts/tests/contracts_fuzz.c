#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/contracts/tests/contracts_fuzz.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { STORED_MAX = 6, STEP_MAX = 3 };

static staff_schedule_row tail_rows[FUZZ_STAGING + 1];

static void preset_approval(uint32_t index, int32_t month, uint32_t shifts) {
    bench_book_to_change()->approval[index] = (staff_approval){.month_day = month, .person = 1, .shifts = shifts};
    fuzz_state.approval[index] = (fuzz_approval){.month = month, .person = 1, .shifts = shifts};
}

static void fill_contracts(uint8_t selector) {
    contracts_book *book = bench_book_to_change();
    uint32_t count = FUZZ_CONTRACTS - selector % 2u;
    for (uint32_t index = 0; index < count; index++) {
        int32_t start = 20000 + (int32_t)index;
        book->contract[index] = (staff_contract){.contract = (uint16_t)(index + 1u), .kind = STAFF_KIND_CIVIL,
                                                 .person = 5, .start_day = start};
        fuzz_state.contract[index] = (fuzz_contract){.number = (uint16_t)(index + 1u), .kind = STAFF_KIND_CIVIL,
                                                     .person = 5, .start = start};
    }
    book->n_contracts = count;
    fuzz_state.n_contracts = count;
}

static void fill_near_full(uint8_t selector) {
    contracts_book *book = bench_book_to_change();
    int32_t month = 10957;
    bool many_rows = selector % 2u == 0;
    uint32_t last = 254u + selector / 2u % 3u;
    uint32_t count = many_rows ? 32u : (uint32_t)FUZZ_APPROVALS - selector / 2u % 2u;
    uint32_t rows = 0;
    for (uint32_t index = 0; index < count; index++) {
        uint32_t held = many_rows ? (index < 31 ? 256u : last) : 1u;
        preset_approval(index, index + 1u == count && many_rows ? 20758 : month, held);
        month = eutime_month_next(month);
        rows += held;
    }
    book->n_approvals = count;
    fuzz_state.n_approvals = count;
    book->n_rows = rows;
    fuzz_state.n_rows = rows;
}

static void fold_stored(const uint8_t *seed) {
    unsigned char bytes[FUZZ_FACT_BYTES];
    int64_t time_us = fuzz_stored_time(seed[11]);
    uint16_t kind = 0;
    uint32_t len;
    if (seed[0] % 5u == 4) {
        kind = STAFF_CONTRACTS_PLANNED_SET;
        len = fuzz_stored_planned(seed, bytes);
    } else {
        len = fuzz_stored_fact(seed, &kind, bytes);
    }
    bench_set_stored_time(time_us);
    if (bench_fold_into(bench_book_to_change(), kind, bytes, len)) fuzz_model_fold(kind, bytes, len, time_us);
}

static void check_facts(void) {
    const bench_output *seen;
    uint32_t wanted = fuzz_wanted.fact_count + (fuzz_wanted.dropped ? 0u : 1u);
    contracts_fuzz_require(contracts_bench_count() == (fuzz_wanted.dropped ? 0u : wanted));
    for (uint32_t index = 0; index < fuzz_wanted.fact_count; index++) {
        seen = contracts_bench_output_at(index);
        contracts_fuzz_require(seen != NULL && seen->kind == fuzz_wanted.fact[index].kind);
        contracts_fuzz_require(seen->len == fuzz_wanted.fact[index].len);
        contracts_fuzz_require(memcmp(seen->bytes, fuzz_wanted.fact[index].bytes, seen->len) == 0);
    }
}

static void check_answer(void) {
    const bench_output *seen = contracts_bench_output_at(fuzz_wanted.fact_count);
    contracts_fuzz_require(seen != NULL && seen->kind == STAFF_ANSWERED_RECORDS && seen->len == sizeof fuzz_wanted.answer);
    contracts_fuzz_require(memcmp(seen->bytes, &fuzz_wanted.answer, sizeof fuzz_wanted.answer) == 0);
}

static void settle(int64_t time_us) {
    const fuzz_fact *fact = fuzz_wanted.fact;
    check_facts();
    if (!fuzz_wanted.dropped) check_answer();
    for (uint32_t index = 0; index < fuzz_wanted.fact_count; index++) {
        fuzz_model_fold(fact[index].kind, fact[index].bytes, fact[index].len, time_us);
    }
    contracts_fuzz_require(fuzz_model_matches());
}

static void step_put(const uint8_t *seed) {
    staff_put_contract request = fuzz_put_request(seed);
    bench_payload payload = {&request, sizeof request, NULL, 0};
    fuzz_decide_put(&request);
    contracts_fuzz_require(bench_send_full(STAFF_CONTRACTS_PUT, &payload, contracts_bench_seconds(BENCH_NOW)) == EVTEST_OK);
    settle(contracts_bench_seconds(BENCH_NOW));
}

static void step_role(const uint8_t *seed) {
    staff_put_role request = fuzz_role_request(seed);
    bench_payload payload = {&request, sizeof request, NULL, 0};
    fuzz_decide_role(&request);
    contracts_fuzz_require(bench_send_full(STAFF_CONTRACTS_PUT_ROLE, &payload, contracts_bench_seconds(BENCH_NOW)) == EVTEST_OK);
    settle(contracts_bench_seconds(BENCH_NOW));
}

static uint32_t decided_approve(const uint8_t *seed, staff_approve *request, int64_t *time_us) {
    fuzz_tail tail = {.rows = tail_rows, .count = fuzz_approve_rows(seed, tail_rows)};
    *request = fuzz_approve_request(seed, &tail);
    *time_us = fuzz_approve_time(seed, request->month_day);
    fuzz_decide_approve(request, &tail, *time_us);
    return tail.count * (uint32_t)sizeof tail_rows[0];
}

static void step_approve(const uint8_t *seed) {
    staff_approve request;
    int64_t time_us = 0;
    uint32_t tail_bytes = decided_approve(seed, &request, &time_us);
    bench_payload payload = {&request, sizeof request, tail_rows, tail_bytes};
    contracts_fuzz_require(bench_send_full(STAFF_CONTRACTS_APPROVE, &payload, time_us) == EVTEST_OK);
    settle(time_us);
}

static void step(const uint8_t *seed) {
    unsigned selector = seed[0] % 8u;
    unsigned mode = seed[15] % 32u;
    if (mode < 30) bench_set_fast(true);
    else bench_set_direct(mode == 30);
    if (selector < 3) step_put(seed);
    else if (selector == 3) step_role(seed);
    else step_approve(seed);
}

static void run(const uint8_t *data, size_t count, size_t stored) {
    for (size_t index = 0; index < count; index++) {
        const uint8_t *seed = data + FUZZ_SETUP_BYTES + index * FUZZ_OP_BYTES;
        if (index < stored) {
            fold_stored(seed);
            contracts_fuzz_require(fuzz_model_matches());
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
    contracts_fuzz_require(ready);
    bench_clear_book();
    fuzz_model_reset();
    if (size > 2 && data[1] % 16u == 0) fill_near_full(data[2]);
    if (size > 2 && data[1] % 16u == 1) fill_contracts(data[2]);
    if (count > stored + STEP_MAX) count = stored + STEP_MAX;
    run(data, count, stored);
    return 0;
}
