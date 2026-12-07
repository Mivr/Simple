#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/mcpserve/tests/mcpserve_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { PRELUDE_MAX = 4, PRELUDE_BYTES = 16, OP_BYTES = 8, OPS_MAX = 24, RAW_MAX = 512, KINDS = 10, PICKS = 4 };

enum { DELIVER_EVERY = 8, ROOM = 70000 };

static const uint32_t mix_prime = 16777619u;
static const uint32_t mix_start = 2166136261u;

static const char *const emails[PICKS] = {"member@example.test", "Member@Example.TEST", "stranger@example.test",
                                          "other@example.test"};
static const char *const bodies[] = {
    "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/list\"}",
    "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"initialize\",\"params\":{}}",
    "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/call\",\"params\":{\"name\":\"tally\",\"arguments\":"
    "{\"action\":\"add\",\"amount\":3}}}",
    "{\"jsonrpc\":\"2.0\",\"id\":\"k\",\"method\":\"tools/call\",\"params\":{\"name\":\"kiosk\",\"arguments\":"
    "{\"action\":\"ping\"}}}",
    "{\"jsonrpc\":\"2.0\",\"id\":5,\"method\":\"tools/call\",\"params\":{\"name\":\"far\",\"arguments\":"
    "{\"action\":\"go\"}}}",
    "{\"jsonrpc\":\"2.0\",\"method\":\"notifications/initialized\"}",
};
static const uint64_t conns[PICKS] = {1, 2, 3, UINT64_MAX};
static const uint32_t counts[] = {0, 1, 2, 99, 100, 101, 3600, UINT32_MAX};
static char raw[RAW_MAX + 1];
static unsigned char packed[ROOM];
static mcpserve_calls before;
static mcpserve_calls prior;
static int64_t clock_us;
static bool opened;

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t pick_count(uint8_t selector) {
    return counts[selector % (sizeof counts / sizeof counts[0])];
}

static evtest_rc fold_as(uint16_t kind, const void *payload, uint32_t length, bool stored) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = clock_us, .stored = stored};
    return evtest_kit_fold(mcpserve_bench_kit(), &event);
}

static uint32_t pack_pending(const uint8_t *bytes) {
    mcpserve_pending pending;
    const char *email = emails[bytes[1] % PICKS];
    uint32_t email_bytes = (uint32_t)strlen(email);
    memset(&pending, 0, sizeof pending);
    pending.conn = conns[bytes[2] % PICKS];
    pending.state = bytes[3] % 4u == 3u ? UINT8_MAX : bytes[3] % 4u;
    pending.reader = bytes[4] % 3u;
    pending.family = bytes[5] < 128u ? bytes[5] % 4u : UINT16_MAX;
    pending.action = bytes[6] < 128u ? bytes[6] % 5u : UINT16_MAX;
    pending.tool = bytes[7] < 128u ? bytes[7] % 5u : (bytes[7] < 192u ? MCPSERVE_TOOL_MAX + 1u : UINT16_MAX);
    pending.email_bytes = (uint16_t)email_bytes;
    pending.headers = bytes[8] % 8u;
    pending.id_bytes = 1;
    memcpy(packed, &pending, sizeof pending);
    packed[sizeof pending] = '7';
    memcpy(packed + sizeof pending + 1u, email, email_bytes);
    return (uint32_t)sizeof pending + 1u + email_bytes;
}

static void prelude_resumed(const uint8_t *bytes) {
    mcpserve_resumed resumed = {conns[bytes[1] % PICKS], pick_count(bytes[2]), bytes[3], {0}};
    if (bytes[3] < 128u) resumed.outcome = bytes[3] % 3u;
    require(fold_as(BENCH_RESUMED, &resumed, sizeof resumed, true) == EVTEST_OK);
}

static void prelude_known(const uint8_t *bytes) {
    const char *email = emails[bytes[1] % PICKS];
    caller_known known = {conns[bytes[2] % PICKS], pick_count(bytes[3]), (uint16_t)strlen(email), 0};
    memcpy(packed, &known, sizeof known);
    memcpy(packed + sizeof known, email, known.email_bytes);
    require(fold_as(BENCH_KNOWN, packed, (uint32_t)sizeof known + known.email_bytes, true) == EVTEST_OK);
}

static void prelude(const uint8_t *bytes) {
    if (bytes[0] % 3u == 0u) require(fold_as(BENCH_PENDING, packed, pack_pending(bytes), true) == EVTEST_OK);
    if (bytes[0] % 3u == 1u) prelude_resumed(bytes);
    if (bytes[0] % 3u == 2u) prelude_known(bytes);
}

static void check_calls(void) {
    const mcpserve_calls *calls = bench_calls();
    for (uint32_t index = 0; index < MCPSERVE_CALLS_MAX; index++) {
        const mcpserve_call *call = &calls->calls[index];
        if (call->used == 0u) continue;
        require(call->used == 1u && call->left_s <= MCPSERVE_WAIT_S && call->fresh <= 1u && call->refused <= 1u);
        require(call->pending.state == MCPSERVE_SENT || call->pending.state == MCPSERVE_PARKED);
        require(call->pending.tool <= MCPSERVE_TOOL_MAX && call->pending.reader <= 1u);
    }
}

static void check_refold(void) {
    memcpy(&before, bench_calls(), sizeof before);
    require(evtest_kit_refold(mcpserve_bench_kit()) == EVTEST_OK);
    require(memcmp(&before, bench_calls(), sizeof before) == 0);
    require(!evtest_kit_spoiled(mcpserve_bench_kit()));
}

static const mcpserve_call *same_call(const mcpserve_call *old) {
    const mcpserve_calls *calls = bench_calls();
    for (uint32_t index = 0; index < MCPSERVE_CALLS_MAX; index++) {
        const mcpserve_call *call = &calls->calls[index];
        if (call->used == 1u && call->pending.conn == old->pending.conn && call->opened_seq == old->opened_seq) return call;
    }
    return NULL;
}

static void check_tick(uint32_t missed) {
    for (uint32_t index = 0; index < MCPSERVE_CALLS_MAX; index++) {
        const mcpserve_call *old = &prior.calls[index];
        const mcpserve_call *now = old->used == 1u ? same_call(old) : NULL;
        uint64_t passed = 1u + (uint64_t)missed;
        uint32_t left = old->left_s > passed ? (uint32_t)(old->left_s - passed) : 0u;
        if (now == NULL) continue;
        require(now->fresh == 0u && now->left_s == (old->fresh != 0u ? old->left_s : left));
    }
}

static bool route_marks(const mcpserve_call *old, uint64_t origin) {
    if (old->used != 1u || origin == 0u) return false;
    if (old->envelope_seq == origin) return true;
    return old->ask_seq == origin && old->pending.state == MCPSERVE_PARKED;
}

static void check_route(uint64_t origin) {
    for (uint32_t index = 0; index < MCPSERVE_CALLS_MAX; index++) {
        const mcpserve_call *old = &prior.calls[index];
        const mcpserve_call *now = &bench_calls()->calls[index];
        if (route_marks(old, origin)) require(now->refused == 1u);
        if (old->used == 1u && old->refused == 0u && old->pending.state == MCPSERVE_SENT && old->envelope_seq != origin) {
            require(now->refused == 0u);
        }
    }
    if (origin == 0u) require(memcmp(&prior, bench_calls(), sizeof prior) == 0);
}

static uint64_t seq_of(const uint8_t *bytes) {
    const mcpserve_call *call = &bench_calls()->calls[bytes[1] % MCPSERVE_CALLS_MAX];
    if (bytes[2] % 4u == 0u) return call->envelope_seq;
    if (bytes[2] % 4u == 1u) return call->ask_seq;
    if (bytes[2] % 4u == 2u) return call->opened_seq;
    return bytes[3];
}

static void fold_route(const uint8_t *bytes) {
    ev_step_refused refused;
    memset(&refused, 0, sizeof refused);
    refused.origin_seq = seq_of(bytes);
    refused.reason = 1;
    refused.origin_system = BENCH_FRONT;
    require(fold_as(EV_KIND_STEP_REFUSED, &refused, sizeof refused, false) == EVTEST_OK);
    check_route(refused.origin_seq);
}

static void fold_tick(const uint8_t *bytes) {
    clock_tick tick = {.missed = pick_count(bytes[1]), .reserved = 0};
    clock_us += (int64_t)(bytes[2] % 4u) * BENCH_SECOND - (bytes[3] < 16u ? 3600 * (int64_t)BENCH_SECOND : 0);
    require(fold_as(BENCH_TICK, &tick, sizeof tick, false) == EVTEST_OK);
    check_tick(tick.missed);
}

static void fold_request(const uint8_t *bytes) {
    call_request request;
    memset(&request, 0, sizeof request);
    request.ticket = (call_ticket){conns[bytes[1] % PICKS], bytes[2], bytes[3] % 2u, 1u + bytes[4] % 3u, 0};
    request.address = (call_address){1u + bytes[5] % 2u, 1};
    require(fold_as((uint16_t)(BENCH_REQUEST_1 + bytes[5] % 2u), &request, sizeof request, true) == EVTEST_OK);
}

static void fold_ask(const uint8_t *bytes) {
    const char *email = emails[bytes[2] % PICKS];
    caller_ask ask = {conns[bytes[1] % PICKS], (uint16_t)strlen(email), 0, 0, {0}};
    memcpy(packed, &ask, sizeof ask);
    memcpy(packed + sizeof ask, email, ask.email_bytes);
    require(fold_as(BENCH_ASK, packed, (uint32_t)sizeof ask + ask.email_bytes, false) == EVTEST_OK);
}

static void fold_ends(const uint8_t *bytes) {
    http_closed closed = {conns[bytes[1] % PICKS], 0, HTTP_CLOSED_PEER_GONE, {0, 0, 0}};
    http_send send = {conns[bytes[1] % PICKS], 0, 0, 0, bytes[2] % 2u, {0, 0, 0}};
    if (bytes[0] % KINDS == 6u) require(fold_as(BENCH_CLOSED, &closed, sizeof closed, false) == EVTEST_OK);
    if (bytes[0] % KINDS == 7u) require(fold_as(BENCH_SEND, &send, sizeof send, true) == EVTEST_OK);
}

static void fold_op(const uint8_t *bytes) {
    memcpy(&prior, bench_calls(), sizeof prior);
    switch (bytes[0] % KINDS) {
    case 0:
        (void)fold_as(BENCH_PENDING, packed, pack_pending(bytes), false);
        return;
    case 1:
        prelude_resumed(bytes);
        return;
    case 2:
        fold_request(bytes);
        return;
    case 3:
        fold_ask(bytes);
        return;
    case 4:
        fold_tick(bytes);
        return;
    case 5:
        fold_route(bytes);
        return;
    default:
        fold_ends(bytes);
        return;
    }
}

static const char *body_of(const uint8_t *bytes, const uint8_t *rest, size_t rest_size) {
    size_t length = rest_size < RAW_MAX ? rest_size : RAW_MAX;
    if (bytes[3] < 224u) return bodies[bytes[3] % (sizeof bodies / sizeof bodies[0])];
    memcpy(raw, rest, length);
    raw[length] = '\0';
    return raw;
}

static uint32_t pack_http(const uint8_t *bytes, const uint8_t *rest, size_t rest_size) {
    bench_http http = mcpserve_bench_call(conns[bytes[1] % PICKS], emails[bytes[2] % PICKS], body_of(bytes, rest, rest_size));
    if (bytes[4] % 4u == 1u) http.check.identity = BENCH_IDENTITY_READER;
    if (bytes[4] % 4u == 2u) http.check.mode = BENCH_MODE_LOG;
    if (bytes[4] % 4u == 3u) http.check.present = 0;
    if (bytes[5] % 2u == 1u) http.version = bytes[5] < 128u ? "" : "2025-06-18";
    if (bytes[6] % 2u == 1u) http.method = bytes[6] < 128u ? "" : "tools/call";
    if (bytes[7] % 4u == 1u) {
        http.force_headers = 1;
        http.headers = (uint8_t)(bytes[7] >> 5);
    }
    return bench_pack(&http, packed, sizeof packed);
}

static uint32_t pack_caller(const uint8_t *bytes, uint16_t kind) {
    const char *email = emails[bytes[2] % PICKS];
    caller_known known = {conns[bytes[1] % PICKS], 1u + bytes[3] % 3u, (uint16_t)strlen(email), 0};
    caller_refused refused = {known.conn, known.email_bytes, bytes[3], {0}};
    uint32_t fixed = kind == BENCH_KNOWN ? (uint32_t)sizeof known : (uint32_t)sizeof refused;
    memcpy(packed, kind == BENCH_KNOWN ? (const void *)&known : (const void *)&refused, fixed);
    memcpy(packed + fixed, email, known.email_bytes);
    return fixed + known.email_bytes;
}

static void check_answers(void) {
    bench_record record;
    uint32_t lasts = 0;
    for (uint32_t nth = 0; bench_nth(BENCH_SEND, nth, &record); nth++) {
        http_send send;
        memcpy(&send, record.payload, sizeof send);
        require(send.bytes <= MCPSERVE_PART_BYTES && send.offset + send.bytes <= send.total);
        require((send.last == 1u) == (send.offset + send.bytes == send.total));
        lasts += send.last;
    }
    require(lasts <= MCPSERVE_CALLS_MAX);
}

static void deliver(const uint8_t *bytes, const uint8_t *rest, size_t rest_size) {
    static const uint16_t kinds[] = {BENCH_RECEIVED, BENCH_RECEIVED, BENCH_KNOWN, BENCH_CALLER_REFUSED, BENCH_TICK};
    uint16_t kind = kinds[bytes[0] % (sizeof kinds / sizeof kinds[0])];
    clock_tick tick = {.missed = pick_count(bytes[1]), .reserved = 0};
    evtest_event event = {.kind = kind, .payload = packed, .time_us = bytes[6] < 8u ? INT64_MIN : clock_us,
                          .stored = true};
    evtest_rc result;
    if (kind == BENCH_RECEIVED) event.len = pack_http(bytes, rest, rest_size);
    if (kind == BENCH_KNOWN || kind == BENCH_CALLER_REFUSED) event.len = pack_caller(bytes, kind);
    if (kind == BENCH_TICK) event = (evtest_event){.kind = kind, .len = sizeof tick, .payload = &tick, .time_us = clock_us};
    memcpy(&prior, bench_calls(), sizeof prior);
    result = evtest_kit_deliver(mcpserve_bench_kit(), &event);
    require(result == EVTEST_OK);
    check_answers();
    require(evtest_kit_fold_delivery(mcpserve_bench_kit(), &event) == EVTEST_OK);
    if (kind == BENCH_TICK) check_tick(tick.missed);
}

static bool delivers(const uint8_t *data, size_t size) {
    uint32_t mixed = mix_start;
    for (size_t place = 0; place < size; place++) mixed = (mixed ^ data[place]) * mix_prime;
    return mixed % DELIVER_EVERY == 0u;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t offset = 1;
    clock_us = bench_t0;
    require(opened ? mcpserve_bench_reset() : mcpserve_bench_open());
    opened = true;
    require(mcpserve_bench_fold(BENCH_KNOWN, packed, pack_caller((const uint8_t[]){0, 0, 0, 40}, BENCH_KNOWN)) == EVTEST_OK);
    for (uint32_t record = 0; record < PRELUDE_MAX && offset + PRELUDE_BYTES <= size && data[offset] < 96u; record++) {
        prelude(data + offset);
        offset += PRELUDE_BYTES;
    }
    for (uint32_t round = 0; round < OPS_MAX && offset + 2u * OP_BYTES <= size && data[offset] < 160u; round++) {
        fold_op(data + offset);
        check_calls();
        offset += OP_BYTES;
    }
    if (offset + OP_BYTES <= size && delivers(data, size)) {
        deliver(data + offset, data + offset + OP_BYTES, size - offset - OP_BYTES);
        check_calls();
    }
    check_refold();
    return 0;
}
