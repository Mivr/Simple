#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/mcpserve/reply/tests/reply_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { PRELUDE_MAX = 4, PRELUDE_BYTES = 16, OP_BYTES = 8, OPS_MAX = 24, KINDS = 8, PICKS = 4, DELIVER_EVERY = 8 };

enum { ROOM = 70000, TEXT_ROOM = 64 };

static const uint32_t mix_prime = 16777619u;
static const uint32_t mix_start = 2166136261u;
static const uint64_t conns[PICKS] = {1, 2, 3, UINT64_MAX};
static const uint32_t counts[] = {0, 1, 2, 99, 100, 101, 3600, UINT32_MAX};
static const char *const versions[] = {"", "2025-06-18", "2026-07-28", "1999-01-01"};
static unsigned char packed[ROOM];
static unsigned char tail[ROOM];
static reply_calls prior;
static reply_calls before;
static int64_t clock_us;
static bool opened;
static bool flagged;
static char answer[BENCH_ANSWER_ROOM];

static void require(bool holds) {
    if (!holds) abort();
}

static evtest_rc fold_as(uint16_t kind, const void *payload, uint32_t length, bool stored) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = clock_us, .stored = stored};
    return evtest_kit_fold(reply_bench_kit(), &event);
}

static uint32_t pack_pending(const uint8_t *bytes) {
    mcpserve_pending pending;
    uint32_t used = sizeof pending;
    memset(&pending, 0, sizeof pending);
    pending.conn = conns[bytes[2] % PICKS];
    pending.state = bytes[3] % 4u == 3u ? UINT8_MAX : bytes[3] % 4u;
    pending.family = bytes[5] < 128u ? bytes[5] % 4u : UINT16_MAX;
    pending.action = bytes[6] < 128u ? bytes[6] % 5u : UINT16_MAX;
    pending.tool = bytes[7] % 5u;
    pending.headers = bytes[8] % 9u;
    pending.id_bytes = 1;
    packed[used++] = bytes[9] % 2u == 0u ? '7' : '"';
    if (bytes[10] % 2u == 1u) {
        const char *version = versions[bytes[11] % PICKS];
        pending.version_bytes = (uint16_t)strlen(version);
        memcpy(packed + used, version, pending.version_bytes);
        used += pending.version_bytes;
    }
    memcpy(packed, &pending, sizeof pending);
    return used;
}

static void prelude(const uint8_t *bytes) {
    require(fold_as(BENCH_PENDING, packed, pack_pending(bytes), true) == EVTEST_OK);
}

static void check_calls(void) {
    const reply_calls *calls = reply_bench_calls();
    for (uint32_t index = 0; index < REPLY_CALLS_MAX; index++) {
        const reply_call *call = &calls->calls[index];
        if (call->used == 0u) continue;
        require(call->used == 1u && call->left_s <= BENCH_WAIT_S && call->fresh <= 1u && call->refused <= 1u);
        require(call->pending.state == MCPSERVE_SENT || call->pending.state == MCPSERVE_PARKED);
    }
}

static void check_refold(void) {
    memcpy(&before, reply_bench_calls(), sizeof before);
    require(evtest_kit_refold(reply_bench_kit()) == EVTEST_OK);
    require(memcmp(&before, reply_bench_calls(), sizeof before) == 0);
    require(!evtest_kit_spoiled(reply_bench_kit()));
}

static void fold_op(const uint8_t *bytes) {
    uint64_t conn = conns[bytes[1] % PICKS];
    clock_tick tick = {.missed = counts[bytes[1] % (sizeof counts / sizeof counts[0])], .reserved = 0};
    clock_us += (int64_t)(bytes[2] % 4u) * BENCH_SECOND;
    switch (bytes[0] % KINDS) {
    case 0:
        (void)fold_as(BENCH_PENDING, packed, pack_pending(bytes), false);
        return;
    case 1:
        require(reply_bench_envelope(conn, BENCH_REQUEST_1 + bytes[2] % 2u) == EVTEST_OK);
        return;
    case 2:
        require(reply_bench_ask(conn) == EVTEST_OK);
        return;
    case 3:
        require(fold_as(BENCH_TICK, &tick, sizeof tick, false) == EVTEST_OK);
        return;
    case 4:
        require(reply_bench_refused(bytes[3] % 3u == 0u ? reply_bench_calls()->calls[bytes[2] % REPLY_CALLS_MAX].envelope_seq : bytes[3],
                bytes[4]) == EVTEST_OK);
        return;
    case 5:
        require(bench_closed(conn) == EVTEST_OK);
        return;
    default:
        require(reply_bench_send_last(conn) == EVTEST_OK);
        return;
    }
}

static bool due(const reply_call *call, uint32_t missed) {
    if (call->used != 1u) return false;
    return call->refused == 1u || (call->fresh == 0u && (uint64_t)call->left_s <= 1u + (uint64_t)missed);
}

static uint32_t check_answers(uint64_t *answered, uint32_t room) {
    bench_record record;
    uint32_t lasts = 0;
    for (uint32_t nth = 0; reply_bench_nth(BENCH_SEND, nth, &record); nth++) {
        http_send send;
        memcpy(&send, record.payload, sizeof send);
        require(send.bytes <= REPLY_PART_BYTES && send.offset + send.bytes <= send.total);
        require((send.last == 1u) == (send.offset + send.bytes == send.total));
        if (send.last == 1u) {
            require(lasts < room);
            answered[lasts++] = send.conn;
        }
    }
    return lasts;
}

static void check_tick_outputs(uint32_t missed) {
    uint64_t answered[REPLY_PARTS_MAX + REPLY_CALLS_MAX];
    uint32_t lasts = check_answers(answered, sizeof answered / sizeof answered[0]);
    uint32_t expected = 0;
    for (uint32_t index = 0; index < REPLY_CALLS_MAX; index++) {
        if (!due(&prior.calls[index], missed)) continue;
        expected++;
        require(lasts > 0u);
    }
    require(lasts == expected);
    for (uint32_t index = 0; index < lasts; index++) {
        const reply_call *call = NULL;
        for (uint32_t place = 0; place < REPLY_CALLS_MAX; place++) {
            if (prior.calls[place].used == 1u && prior.calls[place].pending.conn == answered[index]) call = &prior.calls[place];
        }
        require(call != NULL && due(call, missed));
    }
}

static uint32_t pack_reply(const uint8_t *bytes, const uint8_t *rest, size_t rest_size) {
    call_reply fixed;
    uint32_t length = rest_size < TEXT_ROOM ? (uint32_t)rest_size : TEXT_ROOM;
    memset(&fixed, 0, sizeof fixed);
    fixed.conn = conns[bytes[1] % PICKS];
    fixed.is_error = bytes[2] % 5u == 4u ? bytes[3] : bytes[2] % 2u;
    fixed.overflow = bytes[4] % 6u == 5u ? bytes[5] : 0u;
    if (bytes[6] % 2u == 0u) {
        memcpy(tail, rest, length);
        fixed.bytes = length;
    } else {
        uint8_t flag = fixed.is_error;
        fixed.bytes = bench_reply_tail(&(bench_text){"Added.", fixed.conn, flag, {0}}, &fixed, tail);
        fixed.is_error = flag;
        fixed.overflow = bytes[4] % 6u == 5u ? bytes[5] : 0u;
    }
    flagged = fixed.is_error > 1u || fixed.overflow != 0u;
    memcpy(packed, &fixed, sizeof fixed);
    memcpy(packed + sizeof fixed, tail, fixed.bytes);
    return (uint32_t)sizeof fixed + fixed.bytes;
}

static void check_reply_outputs(uint64_t conn) {
    uint64_t answered[REPLY_PARTS_MAX];
    uint32_t lasts = check_answers(answered, sizeof answered / sizeof answered[0]);
    uint32_t sent = 0;
    for (uint32_t index = 0; index < REPLY_CALLS_MAX; index++) {
        const reply_call *call = &prior.calls[index];
        if (call->used == 1u && call->pending.conn == conn && call->pending.state == MCPSERVE_SENT && call->refused == 0u) sent = 1;
    }
    require(lasts == sent);
    if (sent == 1u) require(answered[0] == conn);
    if (sent == 1u && flagged) {
        uint32_t used = reply_bench_answer(conn, answer, sizeof answer - 1u);
        answer[used] = '\0';
        require(strncmp(answer, "HTTP/1.1 500 ", 13) == 0);
    }
    require(reply_bench_count(BENCH_SEND) <= REPLY_PARTS_MAX);
}

static void deliver_tick(uint32_t missed) {
    clock_tick tick = {.missed = missed, .reserved = 0};
    evtest_event event = {.kind = BENCH_TICK, .len = sizeof tick, .payload = &tick, .time_us = clock_us, .stored = false};
    memcpy(&prior, reply_bench_calls(), sizeof prior);
    require(evtest_kit_deliver(reply_bench_kit(), &event) == EVTEST_OK);
    check_tick_outputs(missed);
    require(evtest_kit_fold_delivery(reply_bench_kit(), &event) == EVTEST_OK);
}

static void deliver_reply(const uint8_t *bytes, const uint8_t *rest, size_t rest_size) {
    evtest_event event = {.kind = BENCH_REPLY, .payload = packed, .time_us = clock_us, .stored = true};
    event.len = pack_reply(bytes, rest, rest_size);
    memcpy(&prior, reply_bench_calls(), sizeof prior);
    require(evtest_kit_deliver(reply_bench_kit(), &event) == EVTEST_OK);
    check_reply_outputs(conns[bytes[1] % PICKS]);
    require(evtest_kit_fold_delivery(reply_bench_kit(), &event) == EVTEST_OK);
}

static bool delivers(const uint8_t *data, size_t size) {
    uint32_t mixed = mix_start;
    for (size_t place = 0; place < size; place++) mixed = (mixed ^ data[place]) * mix_prime;
    return mixed % DELIVER_EVERY == 0u;
}

static size_t run_prelude(const uint8_t *data, size_t size) {
    size_t offset = 1;
    for (uint32_t record = 0; record < PRELUDE_MAX && offset + PRELUDE_BYTES <= size && data[offset] < 96u; record++) {
        prelude(data + offset);
        offset += PRELUDE_BYTES;
    }
    return offset;
}

static size_t run_ops(const uint8_t *data, size_t size, size_t offset) {
    for (uint32_t round = 0; round < OPS_MAX && offset + 2u * OP_BYTES <= size && data[offset] < 160u; round++) {
        fold_op(data + offset);
        check_calls();
        offset += OP_BYTES;
    }
    return offset;
}

static void run_delivery(const uint8_t *data, size_t size, size_t offset) {
    if (offset + OP_BYTES > size || !delivers(data, size)) return;
    if (data[offset] % 2u == 0u) deliver_tick(counts[data[offset + 1u] % (sizeof counts / sizeof counts[0])]);
    else deliver_reply(data + offset, data + offset + OP_BYTES, size - offset - OP_BYTES);
    check_calls();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t offset = 0;
    clock_us = reply_bench_t0;
    require(opened ? reply_bench_reset() : reply_bench_open());
    opened = true;
    offset = run_ops(data, size, run_prelude(data, size));
    run_delivery(data, size, offset);
    check_refold();
    return 0;
}
