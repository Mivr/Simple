#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/outcall/tests/outcall_bench.h"
#include "lib/mod/outcall/tests/outcall_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { PRELUDE_MAX = 12, PRELUDE_BYTES = 16, OP_BYTES = 8, OPS_MAX = 64, DRAIN_TICKS = 400, SECOND = 1000000 };

typedef struct fuzz_run {
    int64_t clock;
    int64_t when;
    uint64_t starts;
    uint64_t last_go;
    uint32_t refusing;
    uint16_t last_kind;
    bool last_stored;
    uint8_t reserved[1];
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
                                    31 * (int64_t)SECOND, 3600 * (int64_t)SECOND, -10 * (int64_t)SECOND,
                                    -3600 * (int64_t)SECOND, 86400 * (int64_t)SECOND, -86400 * (int64_t)SECOND};
    if (selector < 200u) return clock + steps[selector % (sizeof steps / sizeof steps[0])];
    return time_picks[selector % (sizeof time_picks / sizeof time_picks[0])];
}

static uint32_t pick_u32(uint8_t selector, uint32_t raw) {
    static const uint32_t picks[] = {0, 1, 2, 8, 9, 3599, 3600, 3601, 15000, 15001, UINT32_MAX};
    if (selector % 2u == 0u) return picks[(selector / 2u) % (sizeof picks / sizeof picks[0])];
    return raw;
}

static void check_refused(void) {
    const evtest *bench = &outcall_bench_kit()->bench;
    ev_head head;
    require(evtest_output_count(bench) == 1u);
    require(evtest_output(bench, 0, &head, NULL));
    require(head.kind == EV_KIND_STEP_REFUSED);
}

static void check_wake(const outcall_model_record *expected, uint32_t nth) {
    evtest_wake_record wake;
    require(evtest_wake(&outcall_bench_kit()->bench, nth, &wake));
    require(memcmp(&wake, expected->payload, sizeof wake) == 0);
}

static void check_output(const outcall_model_record *expected, uint32_t nth, uint16_t input_kind, uint64_t input_seq) {
    ev_head head;
    const unsigned char *payload = NULL;
    require(evtest_output(&outcall_bench_kit()->bench, nth, &head, &payload));
    require(memcmp(&head, &expected->head, sizeof head) == 0);
    require(memcmp(payload, expected->payload, head.len) == 0);
    if (head.kind == OUTCALL_BENCH_GO) require(input_kind == OUTCALL_BENCH_TICK && head.cause == input_seq);
    if (head.kind == OUTCALL_BENCH_GO) run.last_go = head.seq;
}

static void check_outputs(uint16_t input_kind, uint64_t input_seq) {
    const evtest *bench = &outcall_bench_kit()->bench;
    uint32_t outputs = 0;
    uint32_t wakes = 0;
    if (model.refused) {
        check_refused();
        return;
    }
    for (uint32_t index = 1; index < model.record_count; index++) {
        const outcall_model_record *expected = &model.records[index];
        if (expected->head.kind == OUTCALL_BENCH_WAKE) check_wake(expected, wakes++);
        else check_output(expected, outputs++, input_kind, input_seq);
    }
    require(outputs == evtest_output_count(bench) && wakes == evtest_wake_count(bench));
}

static void check_state(void) {
    require(memcmp(outcall_bench_calls(), &model.book.calls, sizeof model.book.calls) == 0);
    require(memcmp(outcall_bench_blobs(), &model.book.blobs, sizeof model.book.blobs) == 0);
    require(model.book.broken == 0u);
}

static void fold_one(uint16_t kind, const void *payload, uint32_t length, int64_t time_us);

static void refusal_due(void) {
    clock_wake due = {.after_s = 1, .from_s = 0};
    fold_one(OUTCALL_BENCH_WAKE, &due, sizeof due, run.when);
}

static void step(uint16_t kind, const void *payload, uint32_t length, bool stored) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = run.when, .stored = stored};
    ev_head head = {.len = length, .kind = kind, .seq = evtest_next_seq(&outcall_bench_kit()->bench),
                    .time_us = run.when};
    evtest_rc stepped;
    model.refusing = run.refusing;
    outcall_codec_refuse(run.refusing);
    stepped = outcall_bench_step(&event);
    outcall_codec_refuse(0);
    outcall_model_step(&model, &head, payload);
    require(stepped == (model.refused ? EVTEST_REFUSED : EVTEST_OK));
    check_outputs(kind, head.seq);
    check_state();
    if (model.refused) refusal_due();
}

static void fold_one(uint16_t kind, const void *payload, uint32_t length, int64_t time_us) {
    ev_head head = {.len = length, .kind = kind, .seq = evtest_next_seq(&outcall_bench_kit()->bench),
                    .time_us = time_us};
    require(outcall_bench_fold(kind, payload, length, time_us) == EVTEST_OK);
    outcall_model_fold(&model, &head, payload);
    check_state();
}

static void fold(uint16_t kind, const void *payload, uint32_t length, int64_t time_us) {
    clock_wake behind = {.after_s = 1, .from_s = 0};
    fold_one(kind, payload, length, time_us);
    fold_one(OUTCALL_BENCH_WAKE, &behind, sizeof behind, time_us);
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

static void prelude_done(const uint8_t *record, int64_t time_us) {
    const outcall_slot *slot = slot_pick(record[2], OUTCALL_PHASE_FLYING);
    outcall_done done;
    memset(&done, 0, sizeof done);
    done.call = slot != NULL && record[4] % 4u != 0u ? slot->want.call : record[5];
    done.service = slot != NULL && record[4] % 4u != 0u ? slot->want.service : record[6];
    done.operation = slot != NULL && record[4] % 4u != 0u ? slot->want.operation : record[7];
    done.attempts = slot != NULL && record[4] % 8u != 1u ? (slot->attempts > 8u ? 8u : slot->attempts) : record[3];
    done.retry_after_s = pick_u32(record[3], record[5]);
    done.outcome = record[6];
    fold(OUTCALL_BENCH_DONE, &done, sizeof done, time_us);
}

static void prelude_want(const uint8_t *record, int64_t time_us) {
    outcall_want want = outcall_bench_want_of(record[2] % 6u, (uint16_t)(record[3] % 10u), pick_u32(record[4], record[5]),
                                              (uint8_t)pick_u32(record[6], record[7]));
    if (record[3] >= 250u) want.service = UINT16_MAX;
    fold(OUTCALL_BENCH_WANT, &want, sizeof want, time_us);
}

static io_blob_stored stored_of(const uint8_t *code) {
    static const uint16_t systems[] = {OUTCALL_BENCH_SYSTEM, OUTCALL_BENCH_SYSTEM, OUTCALL_BENCH_SYSTEM + 1, 0, 1, 16,
                                       UINT16_MAX};
    static const uint8_t sources[] = {1, 1, 1, 2, 0, UINT8_MAX};
    io_blob_stored stored = outcall_bench_stored_of(systems[code[1] % 7u], sources[code[2] % 6u], code[3] % 8u);
    stored.stream = read_u64(code);
    stored.bytes = code[4] % 2u != 0u ? UINT64_MAX : read_u64(code);
    memset(stored.hash, code[6], sizeof stored.hash);
    return stored;
}

static void prelude_stored(const uint8_t *record, int64_t time_us) {
    io_blob_stored stored = stored_of(record + 1);
    fold(OUTCALL_BENCH_STORED, &stored, sizeof stored, time_us);
}

static void prelude_record(const uint8_t *record) {
    int64_t time_us = pick_time(record[1], run.clock);
    clock_tick tick = {.missed = pick_u32(record[2], record[3]), .reserved = 0};
    ev_started started = {.starts = read_u64(record + 8)};
    switch (record[0] % 7u) {
    case 0: prelude_want(record, time_us); break;
    case 1: prelude_go(record, time_us); break;
    case 2: prelude_result(record, time_us); break;
    case 3: fold(OUTCALL_BENCH_TICK, &tick, sizeof tick, time_us); break;
    case 4: prelude_done(record, time_us); break;
    case 5: prelude_stored(record, time_us); break;
    default: fold(EV_KIND_STARTED, &started, sizeof started, time_us); break;
    }
}

static const outcall_slot *slot_pick(uint8_t selector, uint8_t phase) {
    const outcall_calls *calls = &model.book.calls;
    for (uint32_t turn = 0; turn < calls->count; turn++) {
        const outcall_slot *slot = &calls->slots[(selector + turn) % calls->count];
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

static void op_want(const uint8_t *code) {
    static const uint16_t services[] = {1, 1, 2, 3, 8, 0, 9, UINT16_MAX};
    outcall_want want = outcall_bench_want_of(code[1] % 6u, services[code[2] % 8u], pick_u32(code[3], code[4] * 131u),
                                              (uint8_t)pick_u32(code[5], code[6]));
    bool stored = want.budget_ms > OUTCALL_BUDGET_MAX_MS || want.attempts_max < 1u || want.attempts_max > 8u;
    run.when = pick_time(code[7], run.clock);
    step(OUTCALL_BENCH_WANT, &want, sizeof want, stored);
}

static void op_tick(const uint8_t *code) {
    clock_tick tick = {.missed = pick_u32(code[1], (uint32_t)code[2] << 8), .reserved = 0};
    int64_t time_us = pick_time(code[3], run.clock);
    if (code[3] < 200u) run.clock = time_us;
    run.when = time_us;
    step(OUTCALL_BENCH_TICK, &tick, sizeof tick, false);
}

static void remember(uint16_t kind, const void *payload, uint32_t length, bool stored) {
    run.last_kind = kind;
    run.last_stored = stored;
    memcpy(run.last, payload, length);
}

static void op_answered(const uint8_t *code) {
    static const uint16_t statuses[] = {200, 204, 401, 429, 503, 599, 600, UINT16_MAX};
    outcall_answered answered = outcall_bench_answered_of(target(code[1], code[2]), code[3] % 11u, statuses[code[4] % 8u]);
    bool stored;
    answered.exchanged = code[5] % 3u;
    answered.retry_after_s = pick_u32(code[6], (uint32_t)code[7] * 977u);
    stored = answered.outcome > 9u || answered.exchanged > 1u || answered.status > 599u;
    remember(OUTCALL_BENCH_ANSWERED, &answered, sizeof answered, stored);
    run.when = run.clock;
    step(OUTCALL_BENCH_ANSWERED, &answered, sizeof answered, stored);
}

static void op_result(const uint8_t *code) {
    static const uint16_t statuses[] = {0, 200, 404, 429, 599, 600, UINT16_MAX, 302};
    outcall_result result = outcall_bench_result_of(target(code[1], code[2]), code[3] % 13u, code[5] % 3u, statuses[code[4] % 8u]);
    bool stored = result.outcome > 10u || result.exchanged > 1u || result.http_status > 599u;
    result.retry_after_s = pick_u32(code[6], (uint32_t)code[7] * 977u);
    result.commands = code[7];
    memset(result.done_arg, code[2], sizeof result.done_arg);
    remember(OUTCALL_BENCH_RESULT, &result, sizeof result, stored);
    run.when = run.clock;
    step(OUTCALL_BENCH_RESULT, &result, sizeof result, stored);
}

static void op_start(const uint8_t *code) {
    ev_head head = {.len = sizeof(ev_started), .kind = EV_KIND_STARTED,
                    .seq = evtest_next_seq(&outcall_bench_kit()->bench), .time_us = pick_time(code[1], run.clock)};
    ev_started started = {.starts = code[2] == 255u ? UINT64_MAX : ++run.starts};
    evtest_rc stepped;
    model.refusing = run.refusing;
    outcall_codec_refuse(run.refusing);
    stepped = outcall_bench_start(started.starts, head.time_us);
    outcall_codec_refuse(0);
    outcall_model_step(&model, &head, (const unsigned char *)&started);
    require(stepped == (model.refused ? EVTEST_REFUSED : EVTEST_OK));
    check_outputs(EV_KIND_STARTED, head.seq);
    check_state();
    if (model.refused) refusal_due();
}

static void op_stored_go(const uint8_t *code) {
    const outcall_slot *slot = slot_pick(code[1], OUTCALL_PHASE_QUEUED);
    outcall_go sent;
    memset(&sent, 0, sizeof sent);
    sent.call = slot != NULL ? slot->want.call : code[2];
    sent.service = slot != NULL ? slot->want.service : code[3];
    sent.deadline_us = pick_time(code[4], run.clock);
    sent.attempt = code[5];
    sent.budget_ms = pick_u32(code[6], code[7]);
    fold(OUTCALL_BENCH_GO, &sent, sizeof sent, pick_time(code[7], run.clock));
}

static void op_stored_blob(const uint8_t *code) {
    io_blob_stored stored = stored_of(code);
    run.when = run.clock;
    step(OUTCALL_BENCH_STORED, &stored, sizeof stored, true);
}

static void op_stored(const uint8_t *code) {
    if (code[6] % 3u == 0u) op_stored_blob(code);
    else op_stored_go(code);
}

static void op_again(void) {
    uint32_t length = run.last_kind == OUTCALL_BENCH_RESULT ? OUTCALL_RESULT_BYTES : OUTCALL_ANSWERED_BYTES;
    if (run.last_kind == 0u) return;
    run.when = run.clock;
    step(run.last_kind, run.last, length, run.last_stored);
}

static uint32_t refusal_of(uint8_t code) {
    static const uint32_t refusals[] = {OUTCALL_REFUSE_GO, OUTCALL_REFUSE_DONE, OUTCALL_REFUSE_GO | OUTCALL_REFUSE_DONE};
    uint32_t choice = (uint32_t)(code / 9u) % 12u;
    if (code % 9u == 0u || code % 9u == 8u) return 0;
    return choice < 3u ? refusals[choice] : 0u;
}

static void operate(const uint8_t *code) {
    run.refusing = refusal_of(code[0]);
    switch (code[0] % 9u) {
    case 0: op_want(code); break;
    case 1: case 2: op_tick(code); break;
    case 3: op_answered(code); break;
    case 4: op_result(code); break;
    case 5: op_start(code); break;
    case 6: op_stored(code); break;
    case 7: op_again(); break;
    default: op_want(code); break;
    }
}

static void drain(void) {
    clock_tick tick = {.missed = OUTCALL_QUEUE_HOLD_MAX_S, .reserved = 0};
    run.refusing = 0;
    for (uint32_t turn = 0; turn < DRAIN_TICKS && model.book.calls.count > 0u; turn++) {
        run.clock = run.clock < INT64_MAX - 3601 * (int64_t)SECOND ? run.clock + 3601 * (int64_t)SECOND : 0;
        run.when = run.clock;
        step(OUTCALL_BENCH_TICK, &tick, sizeof tick, false);
    }
}

static void preset_blobs(const uint8_t *data) {
    outcall_blobs image;
    memset(&image, 0, sizeof image);
    image.system = data[1] % 2u == 0u ? (uint16_t)OUTCALL_BENCH_SYSTEM : (uint16_t)(data[1] % 17u);
    for (uint32_t outcome = 0; outcome < OUTCALL_BLOB_OUTCOMES; outcome++) image.by_outcome[outcome] = UINT32_MAX - data[2u + outcome] % 3u;
    require(evtest_kit_preset(outcall_bench_kit(), "outcall.blobs", &image, sizeof image) == EVTEST_OK);
    model.book.blobs = image;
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
    if (data[0] >= 128u && size >= 8u) preset_blobs(data);
    prelude = data[0] % (PRELUDE_MAX + 1u);
    if (prelude > (size - 1u) / PRELUDE_BYTES) prelude = (size - 1u) / PRELUDE_BYTES;
    for (size_t index = 0; index < prelude; index++) prelude_record(data + 1u + index * PRELUDE_BYTES);
    for (offset = 1u + prelude * PRELUDE_BYTES; offset + OP_BYTES <= size && ops < OPS_MAX; offset += OP_BYTES) {
        operate(data + offset);
        ops++;
    }
    require(outcall_model_settled(&model));
    drain();
    require(outcall_model_answered(&model));
    require(outcall_bench_book()->go_not_from_tick == 0u);
    return 0;
}
