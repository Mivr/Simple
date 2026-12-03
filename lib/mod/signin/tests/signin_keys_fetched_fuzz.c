#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/keyset/keyset.h"
#include "lib/mod/signin/tests/signin_bench.h"
#include "lib/mod/signin/tests/signin_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { OP_BYTES = 8, OPS_MAX = 40, PRELUDE_OPS = 6, SECOND = 1000000, LONG_TEXT = 260 };

static signin_model model;
static signin_bench_record record;
static _Alignas(8) unsigned char keys[SIGNIN_KEYS_MAX + KEYSET_KEY_RECORD_BYTES];
static char long_text[LONG_TEXT];
static int64_t clock_now;
static bool opened;

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t read_u32(const uint8_t *bytes) {
    uint32_t value;
    memcpy(&value, bytes, sizeof value);
    return value;
}

static int64_t pick_time(uint8_t selector) {
    static const int64_t steps[] = {0, SECOND, 2 * SECOND, 59 * (int64_t)SECOND, 3600 * (int64_t)SECOND,
                                    -SECOND, -86400 * (int64_t)SECOND, 86400 * (int64_t)SECOND};
    static const int64_t picks[] = {INT64_MIN, INT64_MIN + 1, -1, 0, 1, SECOND - 1, INT64_MAX - 1, INT64_MAX};
    if (selector >= 200u) return picks[selector % (sizeof picks / sizeof picks[0])];
    if (clock_now > INT64_MAX / 2 || clock_now < INT64_MIN / 2) clock_now = signin_bench_t0;
    clock_now += steps[selector % (sizeof steps / sizeof steps[0])];
    return clock_now;
}

static uint32_t pick_u32(uint8_t selector, const uint8_t *raw) {
    static const uint32_t picks[] = {0, 1, 58, 59, 60, 61, 86399, 86400, UINT32_MAX - 1u, UINT32_MAX};
    if (selector % 2u == 0u) return picks[(selector / 2u) % (sizeof picks / sizeof picks[0])];
    return read_u32(raw);
}

static const char *pick_text(uint8_t selector) {
    static const char *const texts[] = {"team.sign.example", "other.sign.example", "", "t", "5c1f0e7a",
                                        "bad kid", "TEAM.SIGN.EXAMPLE"};
    uint32_t count = sizeof texts / sizeof texts[0];
    if (selector % 16u < count) return texts[selector % 16u];
    memset(long_text, 'k', sizeof long_text);
    long_text[selector % 3u == 0u ? 253u : (selector % 3u == 1u ? 128u : 129u)] = '\0';
    return long_text;
}

static caller_check pick_check(const uint8_t *operation) {
    static const int64_t exps[] = {0, 1767225600, INT64_MIN, INT64_MAX, INT64_MIN / 2, INT64_MAX / 2 + 1, -1};
    caller_check check;
    memset(&check, 0, sizeof check);
    check.present = operation[1] < 192u ? 1u : operation[1];
    check.checked = operation[2] < 192u ? 1u : operation[2];
    check.verdict = operation[3] < 128u ? (uint8_t)(operation[3] % 16u) : operation[3];
    check.verdict_class = operation[4];
    check.mode = operation[5];
    check.identity = operation[6] % 8u;
    check.times = operation[6] / 8u;
    check.exp_utc = exps[operation[7] % (sizeof exps / sizeof exps[0])];
    return check;
}

static void request(const uint8_t *operation, bool stored) {
    signin_bench_call call;
    memset(&call, 0, sizeof call);
    call.check = pick_check(operation);
    call.kid = pick_text(operation[7]);
    call.reason = (uint8_t)(operation[0] / 16u % 6u);
    if (operation[0] & 8u) signin_bench_refused_record(&record, &call);
    else signin_bench_received_record(&record, &call);
    uint16_t kind = (operation[0] & 8u) ? SIGNIN_BENCH_REFUSED : SIGNIN_BENCH_RECEIVED;
    int64_t time_us = pick_time(operation[2]);
    require(stored ? signin_model_stored(&model, kind, &record, time_us) : signin_model_step(&model, kind, &record, time_us));
}

static void tick(const uint8_t *operation, bool stored) {
    clock_tick event = {.missed = pick_u32(operation[1], operation + 4)};
    int64_t time_us = pick_time(operation[2]);
    memset(&record, 0, sizeof record);
    memcpy(record.bytes, &event, sizeof event);
    record.length = sizeof event;
    require(stored ? signin_model_stored(&model, SIGNIN_BENCH_TICK, &record, time_us)
                   : signin_model_step(&model, SIGNIN_BENCH_TICK, &record, time_us));
}

static void issuer(const uint8_t *operation, bool stored) {
    const char *host = pick_text(operation[1]);
    int64_t time_us = pick_time(operation[2]);
    signin_bench_issuer_record(&record, host, (uint32_t)strlen(host));
    require(stored ? signin_model_stored(&model, SIGNIN_BENCH_ISSUER, &record, time_us)
                   : signin_model_step(&model, SIGNIN_BENCH_ISSUER, &record, time_us));
}

static void fetched(const uint8_t *operation) {
    static const uint32_t parts[] = {0, 656, 1312, 1968, 2624, 1, 655, 657, 2623, 2625, 3280};
    uint32_t bytes = operation[3] < 240u ? parts[operation[3] % (sizeof parts / sizeof parts[0])] : read_u32(operation + 4) % 2800u;
    const char *host = pick_text(operation[1]);
    if (strlen(host) + bytes > SIGNIN_KEYS_FETCHED_TAIL_MAX + 8u) bytes = 0;
    signin_bench_keys_of(keys, 5, operation[5]);
    signin_bench_fetched_record(&record, host, keys, bytes);
    require(signin_model_stored(&model, SIGNIN_BENCH_FETCHED, &record, pick_time(operation[2])));
}

static void stored_op(const uint8_t *operation) {
    switch (operation[0] % 4u) {
    case 0: issuer(operation, true); break;
    case 1: fetched(operation); break;
    case 2: tick(operation, true); break;
    default: request(operation, true); break;
    }
}

static void live_op(const uint8_t *operation) {
    switch (operation[0] % 8u) {
    case 0: tick(operation, false); break;
    case 1: request(operation, false); break;
    case 2: issuer(operation, false); break;
    case 3: fetched(operation); break;
    case 4: require(signin_model_started(&model, 1u + operation[1], pick_time(operation[2]))); break;
    default: stored_op(operation); break;
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t ops = size / OP_BYTES;
    if (!opened) opened = signin_bench_open();
    require(opened && signin_bench_reset());
    signin_model_reset(&model);
    clock_now = signin_bench_t0;
    for (size_t index = 0; index < ops && index < OPS_MAX; index++) {
        const uint8_t *operation = data + index * OP_BYTES;
        if (index < PRELUDE_OPS) stored_op(operation);
        else live_op(operation);
    }
    return 0;
}
