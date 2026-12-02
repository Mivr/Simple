#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/outcall/tests/outcall_bench.h"
#include "lib/mod/outcall/tests/outcall_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { PRELUDE_MAX = 12, PRELUDE_BYTES = 16, OP_BYTES = 8, OPS_MAX = 64, SECOND = 1000000 };

typedef struct {
    int64_t clock;
    uint64_t starts;
    uint64_t last_go;
    uint16_t last_kind;
    bool last_stored;
    uint8_t reserved[5];
    unsigned char last[OUTCALL_ANSWERED_BYTES];
} fuzz_run;

static outcall_model model;
static fuzz_run run;
static bool opened;

static void require(bool holds) {
    if (!holds) abort();
}

static uint64_t read_u64(const uint8_t *bytes) {
    uint64_t value;
    memcpy(&value, bytes, sizeof value);
    return value;
}

static const int64_t time_picks[] = {INT64_MIN, INT64_MIN + 1, -1, 0, 1, INT64_MAX - 20 * (int64_t)SECOND,
                                     INT64_MAX - 20 * (int64_t)SECOND + 1, INT64_MAX - 1, INT64_MAX};

static int64_t pick_time(uint8_t selector, int64_t clock) {
    static const int64_t steps[] = {0, (int64_t)SECOND, 5 * (int64_t)SECOND, 15 * (int64_t)SECOND,
                                    31 * (int64_t)SECOND, 3600 * (int64_t)SECOND, -10 * (int64_t)SECOND};
    if (selector < 200u) return clock + steps[selector % (sizeof steps / sizeof steps[0])];
    return time_picks[selector % (sizeof time_picks / sizeof time_picks[0])];
}

static uint32_t pick_u32(uint8_t selector, uint32_t raw) {
    static const uint32_t picks[] = {0, 1, 2, 8, 9, 3599, 3600, 3601, 15000, 15001, UINT32_MAX};
    if (selector % 2u == 0u) return picks[(selector / 2u) % (sizeof picks / sizeof picks[0])];
    return raw;
}

static void check_outputs(uint16_t input_kind, uint64_t input_seq) {
    const evtest *bench = &outcall_bench_kit()->bench;
    require(evtest_output_count(bench) + 1u == model.record_count);
    for (uint32_t index = 0; index < evtest_output_count(bench); index++) {
        const outcall_model_record *expected = &model.records[index + 1u];
        ev_head head;
        const unsigned char *payload = NULL;
        require(evtest_output(bench, index, &head, &payload));
        require(memcmp(&head, &expected->head, sizeof head) == 0);
        require(memcmp(payload, expected->payload, head.len) == 0);
        if (head.kind == OUTCALL_BENCH_GO) require(input_kind == OUTCALL_BENCH_TICK && head.cause == input_seq);
        if (head.kind == OUTCALL_BENCH_GO) run.last_go = head.seq;
    }
}

static void check_state(void) {
    require(memcmp(outcall_bench_calls(), &model.calls, sizeof model.calls) == 0);
    require(model.broken == 0u);
}

static void step(uint16_t kind, const void *payload, uint32_t length, int64_t time_us, bool stored) {
    ev_head head = {.len = length, .kind = kind, .seq = evtest_next_seq(&outcall_bench_kit()->bench),
                    .time_us = time_us};
    evtest_rc stepped;
    if (stored) stepped = outcall_bench_step_stored(kind, payload, length, time_us);
    else if (kind == OUTCALL_BENCH_TICK) stepped = outcall_bench_tick(time_us, ((const clock_tick *)payload)->missed);
    else if (kind == OUTCALL_BENCH_RESULT) stepped = outcall_bench_result(payload, time_us);
    else if (kind == OUTCALL_BENCH_ANSWERED) stepped = outcall_bench_answered(payload, time_us);
    else stepped = outcall_bench_step_want(payload, time_us);
    require(stepped == EVTEST_OK);
    outcall_model_step(&model, &head, payload);
    check_outputs(kind, head.seq);
    check_state();
}

static void fold(uint16_t kind, const void *payload, uint32_t length, int64_t time_us) {
    ev_head head = {.len = length, .kind = kind, .seq = evtest_next_seq(&outcall_bench_kit()->bench),
                    .time_us = time_us};
    require(outcall_bench_fold(kind, payload, length, time_us) == EVTEST_OK);
    outcall_model_fold(&model, &head, payload);
    check_state();
}

static const outcall_slot *slot_pick(uint8_t selector, uint8_t phase);
static uint64_t target(uint8_t selector, uint64_t raw);

static void prelude_go(const uint8_t *record, int64_t time_us) {
    outcall_go sent;
    const outcall_slot *slot = slot_pick(record[2], OUTCALL_PHASE_QUEUED);
    memset(&sent, 0, sizeof sent);
    memcpy(&sent.starts, record + 8, sizeof sent.starts);
    memcpy(&sent.start_by_us, record + 8, sizeof sent.start_by_us);
    sent.deadline_us = pick_time(record[3], run.clock);
    sent.call = slot != NULL && record[4] % 4u != 0u ? slot->want.call : record[5];
    sent.service = slot != NULL && record[4] % 4u != 0u ? slot->want.service : record[6];
    sent.budget_ms = pick_u32(record[7], record[5]);
    sent.attempt = record[6];
    fold(OUTCALL_BENCH_GO, &sent, sizeof sent, time_us);
}

static void prelude_result(const uint8_t *record, int64_t time_us) {
    outcall_result result;
    memset(&result, 0, sizeof result);
    result.go_seq = target(record[2], read_u64(record + 8));
    result.retry_after_s = pick_u32(record[3], record[4]);
    result.commands = record[5];
    result.http_status = (uint16_t)(record[6] * 3u);
    result.outcome = record[7];
    result.exchanged = record[4] % 3u;
    memset(result.done_arg, record[3], sizeof result.done_arg);
    fold(OUTCALL_BENCH_RESULT, &result, sizeof result, time_us);
}

static void prelude_want(const uint8_t *record, int64_t time_us) {
    outcall_want want = outcall_bench_want_of(record[2] % 6u, (uint16_t)(record[3] % 10u), pick_u32(record[4], record[5]),
                                              (uint8_t)pick_u32(record[6], record[7]));
    if (record[3] >= 250u) want.service = UINT16_MAX;
    fold(OUTCALL_BENCH_WANT, &want, sizeof want, time_us);
}

static void prelude_record(const uint8_t *record) {
    int64_t time_us = pick_time(record[1], run.clock);
    clock_tick tick = {.missed = pick_u32(record[2], record[3]), .reserved = 0};
    ev_started started = {.starts = read_u64(record + 8)};
    switch (record[0] % 5u) {
    case 0: prelude_want(record, time_us); break;
    case 1: prelude_go(record, time_us); break;
    case 2: prelude_result(record, time_us); break;
    case 3: fold(OUTCALL_BENCH_TICK, &tick, sizeof tick, time_us); break;
    default: fold(EV_KIND_STARTED, &started, sizeof started, time_us); break;
    }
}

static const outcall_slot *slot_pick(uint8_t selector, uint8_t phase) {
    for (uint32_t turn = 0; turn < model.calls.count; turn++) {
        const outcall_slot *slot = &model.calls.slots[(selector + turn) % model.calls.count];
        if (slot->phase == phase) return slot;
    }
    return NULL;
}

static uint64_t target(uint8_t selector, uint64_t raw) {
    const outcall_slot *slot = slot_pick(selector, OUTCALL_PHASE_FLYING);
    if (selector % 4u == 0u && slot != NULL) return slot->go_seq;
    if (selector % 4u == 1u) return run.last_go;
    if (selector % 4u == 2u) return raw % 4u == 0u ? UINT64_MAX : raw % 3u;
    return slot != NULL ? slot->go_seq : raw;
}

static void op_want(const uint8_t *op) {
    static const uint16_t services[] = {1, 1, 2, 3, 8, 0, 9, UINT16_MAX};
    outcall_want want = outcall_bench_want_of(op[1] % 6u, services[op[2] % 8u], pick_u32(op[3], op[4] * 131u),
                                              (uint8_t)pick_u32(op[5], op[6]));
    bool stored = want.budget_ms > OUTCALL_BUDGET_MAX_MS || want.attempts_max < 1u || want.attempts_max > 8u;
    step(OUTCALL_BENCH_WANT, &want, sizeof want, pick_time(op[7], run.clock), stored);
}

static void op_tick(const uint8_t *op) {
    clock_tick tick = {.missed = pick_u32(op[1], (uint32_t)op[2] << 8), .reserved = 0};
    int64_t time_us = pick_time(op[3], run.clock);
    if (op[3] < 200u) run.clock = time_us;
    step(OUTCALL_BENCH_TICK, &tick, sizeof tick, time_us, false);
}

static void remember(uint16_t kind, const void *payload, uint32_t length, bool stored) {
    run.last_kind = kind;
    run.last_stored = stored;
    memcpy(run.last, payload, length);
}

static void op_answered(const uint8_t *op) {
    static const uint16_t statuses[] = {200, 204, 401, 429, 503, 599, 600, UINT16_MAX};
    outcall_answered answered = outcall_bench_answered_of(target(op[1], op[2]), op[3] % 11u, statuses[op[4] % 8u]);
    bool stored;
    answered.exchanged = op[5] % 3u;
    answered.retry_after_s = pick_u32(op[6], (uint32_t)op[7] * 977u);
    stored = answered.outcome > 9u || answered.exchanged > 1u || answered.status > 599u;
    remember(OUTCALL_BENCH_ANSWERED, &answered, sizeof answered, stored);
    step(OUTCALL_BENCH_ANSWERED, &answered, sizeof answered, run.clock, stored);
}

static void op_result(const uint8_t *op) {
    static const uint16_t statuses[] = {0, 200, 404, 429, 599, 600, UINT16_MAX, 302};
    outcall_result result = outcall_bench_result_of(target(op[1], op[2]), op[3] % 13u, op[5] % 3u, statuses[op[4] % 8u]);
    bool stored = result.outcome > 10u || result.exchanged > 1u || result.http_status > 599u;
    result.retry_after_s = pick_u32(op[6], (uint32_t)op[7] * 977u);
    result.commands = op[7];
    memset(result.done_arg, op[2], sizeof result.done_arg);
    remember(OUTCALL_BENCH_RESULT, &result, sizeof result, stored);
    step(OUTCALL_BENCH_RESULT, &result, sizeof result, run.clock, stored);
}

static void op_start(const uint8_t *op) {
    ev_head head = {.len = sizeof(ev_started), .kind = EV_KIND_STARTED,
                    .seq = evtest_next_seq(&outcall_bench_kit()->bench), .time_us = pick_time(op[1], run.clock)};
    ev_started started = {.starts = op[2] == 255u ? UINT64_MAX : ++run.starts};
    require(outcall_bench_start(started.starts, head.time_us) == EVTEST_OK);
    outcall_model_step(&model, &head, (const unsigned char *)&started);
    check_outputs(EV_KIND_STARTED, head.seq);
    check_state();
}

static void op_stored_go(const uint8_t *op) {
    const outcall_slot *slot = slot_pick(op[1], OUTCALL_PHASE_QUEUED);
    outcall_go sent;
    memset(&sent, 0, sizeof sent);
    sent.call = slot != NULL ? slot->want.call : op[2];
    sent.service = slot != NULL ? slot->want.service : op[3];
    sent.deadline_us = pick_time(op[4], run.clock);
    sent.attempt = op[5];
    sent.budget_ms = pick_u32(op[6], op[7]);
    fold(OUTCALL_BENCH_GO, &sent, sizeof sent, pick_time(op[7], run.clock));
}

static void op_again(void) {
    uint32_t length = run.last_kind == OUTCALL_BENCH_RESULT ? OUTCALL_RESULT_BYTES : OUTCALL_ANSWERED_BYTES;
    if (run.last_kind == 0u) return;
    step(run.last_kind, run.last, length, run.clock, run.last_stored);
}

static void operate(const uint8_t *op) {
    switch (op[0] % 9u) {
    case 0: op_want(op); break;
    case 1: case 2: op_tick(op); break;
    case 3: op_answered(op); break;
    case 4: op_result(op); break;
    case 5: op_start(op); break;
    case 6: op_stored_go(op); break;
    case 7: op_again(); break;
    default: op_want(op); break;
    }
}

static void begin(void) {
    if (!opened) {
        require(outcall_bench_open());
        opened = true;
    }
    require(outcall_bench_reset());
    outcall_model_reset(&model);
    memset(&run, 0, sizeof run);
    run.clock = outcall_bench_t0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t prelude;
    size_t offset;
    size_t ops = 0;
    if (size < 1u) return 0;
    begin();
    prelude = data[0] % (PRELUDE_MAX + 1u);
    if (prelude > (size - 1u) / PRELUDE_BYTES) prelude = (size - 1u) / PRELUDE_BYTES;
    for (size_t index = 0; index < prelude; index++) prelude_record(data + 1u + index * PRELUDE_BYTES);
    for (offset = 1u + prelude * PRELUDE_BYTES; offset + OP_BYTES <= size && ops < OPS_MAX; offset += OP_BYTES) {
        operate(data + offset);
        ops++;
    }
    require(outcall_model_settled(&model));
    require(outcall_bench_book()->go_not_from_tick == 0u);
    return 0;
}
