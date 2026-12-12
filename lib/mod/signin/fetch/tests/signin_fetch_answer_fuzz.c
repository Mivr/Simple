#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/signin/fetch/tests/signin_fetch_bench.h"
#include "lib/mod/signin/fetch/tests/signin_fetch_doc.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { OP_BYTES = 8, OPS_MAX = 24, PRELUDE_OPS = 4, HOST_LONG = 253, RECORD_BYTES = 4096 };

static signin_fetch_doc doc;
static _Alignas(8) unsigned char record[RECORD_BYTES];
static char long_host[HOST_LONG + 1];
static bool opened;

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t read_u32(const uint8_t *bytes) {
    uint32_t value;
    memcpy(&value, bytes, sizeof value);
    return value;
}

static uint32_t pick_u32(uint8_t selector, const uint8_t *raw) {
    static const uint32_t picks[] = {0, 1, 59, 60, 899, 900, 3599, 3600, UINT32_MAX - 1u, UINT32_MAX};
    if (selector % 2u == 0u) return picks[(selector / 2u) % (sizeof picks / sizeof picks[0])];
    return read_u32(raw);
}

static int64_t pick_time(uint8_t selector) {
    static const int64_t picks[] = {INT64_MIN, INT64_MIN + 1, -1, 0, 1, INT64_MAX};
    int64_t now = signin_fetch_bench_now();
    if (selector < 200u) return now + (int64_t)(selector % 7u) * SIGNIN_FETCH_BENCH_SECOND - 3 * SIGNIN_FETCH_BENCH_SECOND;
    return picks[selector % (sizeof picks / sizeof picks[0])];
}

static const char *pick_host(uint8_t selector) {
    static const char *const hosts[] = {"keys.team.example", "keys.other.example", "", "Keys.Bad", "a", "-x.y"};
    if (selector % 8u < sizeof hosts / sizeof hosts[0]) return hosts[selector % 8u];
    memset(long_host, 'k', HOST_LONG);
    long_host[HOST_LONG] = '\0';
    return long_host;
}

static uint32_t pick_call(uint8_t selector, const uint8_t *raw) {
    const signin_pace *pace = signin_fetch_bench_pace();
    if (selector % 4u == 0u) return pace->in_flight;
    if (selector % 4u == 1u) return pace->last_call + 1u;
    return pick_u32(selector, raw);
}

static uint32_t issuer_record(const char *host) {
    signin_issuer fixed;
    uint32_t bytes = (uint32_t)strlen(host);
    memset(&fixed, 0, sizeof fixed);
    fixed.host_bytes = (uint16_t)bytes;
    memcpy(record, &fixed, sizeof fixed);
    memcpy(record + sizeof fixed, host, bytes);
    return (uint32_t)sizeof fixed + bytes;
}

static signin_fetch_status status_of(const uint8_t *operation) {
    signin_fetch_status status;
    memset(&status, 0, sizeof status);
    status.call = pick_call(operation[1], operation + 4);
    status.phase = (uint8_t)(operation[2] % 4u);
    status.reason = operation[3];
    status.outcome = (uint8_t)(operation[5] < 128u ? operation[5] % 12u : operation[5]);
    status.keys = operation[6];
    status.skipped = operation[7];
    status.http_status = (uint16_t)(operation[4] * 7u);
    status.retry_after_s = pick_u32(operation[7], operation + 4);
    return status;
}

static outcall_go go_of(const uint8_t *operation) {
    outcall_go sent;
    memset(&sent, 0, sizeof sent);
    sent.call = pick_call(operation[1], operation + 4);
    sent.service = (uint16_t)(operation[2] % 3u);
    sent.operation = (uint16_t)(operation[3] % 3u);
    sent.budget_ms = pick_u32(operation[5], operation + 4);
    sent.start_by_us = pick_time(operation[6]);
    sent.deadline_us = pick_time(operation[7]);
    sent.attempt = operation[3];
    return sent;
}

static signin_pace held;

static void due_wake(void) {
    clock_wake wake = {.after_s = 1, .from_s = 0};
    require(signin_fetch_bench_fold(SIGNIN_FETCH_BENCH_WAKE, &wake, sizeof wake, true) == EVTEST_OK);
}

static void fold_status(const signin_fetch_status *status) {
    bool opens = status->phase == SIGNIN_STARTED;
    bool closes;
    memcpy(&held, signin_fetch_bench_pace(), sizeof held);
    closes = status->phase == SIGNIN_ENDED && held.in_flight != 0u && status->call == held.in_flight;
    require(signin_fetch_bench_fold(SIGNIN_FETCH_BENCH_STATUS, status, sizeof *status, true) == EVTEST_OK);
    if (!opens && !closes) require(memcmp(&held, signin_fetch_bench_pace(), sizeof held) == 0);
    if (opens || closes) require(signin_fetch_bench_pace()->go_seq == 0u);
    if (closes) require(signin_fetch_bench_pace()->in_flight == 0u);
}

static void stored_op(const uint8_t *operation, uint8_t which) {
    signin_fetch_status status = status_of(operation);
    outcall_go sent = go_of(operation);
    clock_tick tick = {.missed = pick_u32(operation[1], operation + 4), .reserved = 0};
    signin_fetch_now now = {.reason = operation[1]};
    switch (which % 5u) {
    case 0: fold_status(&status); break;
    case 1:
        require(signin_fetch_bench_fold(SIGNIN_FETCH_BENCH_ISSUER, record, issuer_record(pick_host(operation[1])),
                                        true) == EVTEST_OK);
        break;
    case 2: require(signin_fetch_bench_fold(SIGNIN_FETCH_BENCH_GO, &sent, sizeof sent, true) == EVTEST_OK); break;
    case 3: require(signin_fetch_bench_fold(SIGNIN_FETCH_BENCH_TICK, &tick, sizeof tick, true) == EVTEST_OK); break;
    default: require(signin_fetch_bench_fold(SIGNIN_FETCH_BENCH_NOW, &now, sizeof now, true) == EVTEST_OK); break;
    }
    due_wake();
}

static void body_of(const uint8_t *operation) {
    static const char *const kids[] = {"k1", "k2", "k3", "k4", "k5"};
    static const char *const bad[] = {"", "{\"keys\":[", "[]", "{\"keys\":[]}", "{\"keys\":[{\"kty\":\"RSA\"}]}"};
    uint8_t choice = operation[6] % 8u;
    if (choice < 5u) {
        signin_fetch_doc_begin(&doc);
        signin_fetch_doc_put(&doc, bad[choice]);
        return;
    }
    signin_fetch_doc_of(&doc, kids, 1u + operation[7] % 5u);
    if (choice == 7u && doc.bytes > 0u) doc.text[operation[5] * 13u % doc.bytes] = (char)operation[4];
}

static void answer_op(const uint8_t *operation) {
    static const uint16_t statuses[] = {200, 200, 200, 401, 403, 429, 500, 0, 999, UINT16_MAX};
    const signin_pace *pace = signin_fetch_bench_pace();
    outcall_answered answered;
    evtest_event event;
    bool awaited;
    uint64_t go_seq = operation[1] % 4u == 0u ? read_u32(operation + 4) : pace->go_seq;
    answered = signin_fetch_bench_answered_of(go_seq, (uint8_t)(operation[2] % 13u), statuses[operation[3] % 10u]);
    answered.retry_after_s = pick_u32(operation[5], operation + 4);
    answered.exchanged = operation[4];
    body_of(operation);
    answered.body_bytes = doc.bytes;
    memcpy(record, &answered, sizeof answered);
    event = (evtest_event){.kind = SIGNIN_FETCH_BENCH_ANSWERED, .len = (uint32_t)sizeof answered + doc.bytes,
                           .payload = record, .time_us = pick_time(operation[7]), .stored = true};
    require(doc.bytes <= RECORD_BYTES - sizeof answered);
    memcpy(record + sizeof answered, doc.text, doc.bytes);
    awaited = pace->in_flight != 0u && pace->go_seq != 0u && go_seq == pace->go_seq;
    require(signin_fetch_bench_kit_step(&event) == EVTEST_OK);
    require(signin_fetch_bench_count(SIGNIN_FETCH_BENCH_RESULT) == (awaited ? 1u : 0u));
}

static void done_op(const uint8_t *operation) {
    outcall_done done;
    memset(&done, 0, sizeof done);
    done.call = pick_call(operation[1], operation + 4);
    done.service = (uint16_t)(operation[2] % 3u);
    done.operation = 1;
    done.outcome = (uint8_t)(operation[3] < 200u ? operation[3] % 12u : operation[3]);
    done.http_status = (uint16_t)(operation[5] * 5u);
    done.retry_after_s = pick_u32(operation[6], operation + 4);
    done.attempts = operation[7] % 3u;
    memcpy(done.done_arg, operation + 4, 4);
    require(signin_fetch_bench_deliver(SIGNIN_FETCH_BENCH_DONE, &done, sizeof done, true) == EVTEST_OK);
    due_wake();
}

static void live_more(const uint8_t *operation) {
    outcall_go sent = go_of(operation);
    switch (operation[0] % 10u) {
    case 5: answer_op(operation); break;
    case 6: require(signin_fetch_bench_start(1u + operation[1]) == EVTEST_OK); break;
    case 7: done_op(operation); break;
    case 8:
        require(signin_fetch_bench_deliver(SIGNIN_FETCH_BENCH_GO, &sent, sizeof sent, true) == EVTEST_OK);
        due_wake();
        break;
    default: stored_op(operation, operation[1]); break;
    }
}

static void live_op(const uint8_t *operation) {
    uint32_t missed = pick_u32(operation[1], operation + 4);
    switch (operation[0] % 10u) {
    case 0: require(signin_fetch_bench_tick_at(pick_time(operation[2]), missed) == EVTEST_OK); break;
    case 1: require(signin_fetch_bench_tick(operation[1] % 3u == 0u ? operation[2] : 0u) == EVTEST_OK); break;
    case 2: require(signin_fetch_bench_issuer(pick_host(operation[1])) == EVTEST_OK); break;
    case 3: require(signin_fetch_bench_token((uint8_t)(operation[1] % 16u)) == EVTEST_OK); break;
    case 4: require(signin_fetch_bench_fetch_now() == EVTEST_OK); break;
    default: live_more(operation); break;
    }
}

static void check_fetched(const signin_fetch_bench_ledger *book, const signin_pace *pace) {
    signin_keys_fetched fixed;
    memcpy(&fixed, book->last_fetched, sizeof fixed);
    require(fixed.keys_bytes % KEYSET_KEY_RECORD_BYTES == 0u && fixed.keys_bytes <= SIGNIN_KEYS_MAX);
    require(fixed.issuer_bytes <= SIGNIN_HOST_MAX);
    require(book->fetched_bytes == sizeof fixed + fixed.issuer_bytes + fixed.keys_bytes);
    require(fixed.issuer_bytes == pace->issuer_bytes);
}

static void check_after(const signin_fetch_bench_ledger *before, uint32_t in_flight_before) {
    const signin_fetch_bench_ledger *book = signin_fetch_bench_book();
    const signin_pace *pace = signin_fetch_bench_pace();
    bool started = book->started != before->started;
    bool ended = book->ended != before->ended;
    require(pace->in_flight != 0u || pace->go_seq == 0u);
    require(pace->issuer_bytes <= SIGNIN_HOST_MAX);
    require(book->started - before->started <= 1u && book->ended - before->ended <= 1u);
    require(!(started && ended));
    require(!started || in_flight_before == 0u);
    require(!ended || in_flight_before != 0u);
    if (book->fetched != before->fetched) check_fetched(book, pace);
    require(book->fetched - before->fetched <= 1u && book->results - before->results <= 1u);
}

static signin_fetch_bench_ledger before;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t ops = size / OP_BYTES;
    if (!opened) opened = signin_fetch_bench_open();
    require(opened && signin_fetch_bench_open());
    for (size_t index = 0; index < ops && index < OPS_MAX; index++) {
        const uint8_t *operation = data + index * OP_BYTES;
        uint32_t in_flight = signin_fetch_bench_pace()->in_flight;
        memcpy(&before, signin_fetch_bench_book(), sizeof before);
        if (index < PRELUDE_OPS) stored_op(operation, operation[0]);
        else live_op(operation);
        if (index >= PRELUDE_OPS) check_after(&before, in_flight);
    }
    return 0;
}
