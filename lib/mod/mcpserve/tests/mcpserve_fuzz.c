#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/mcpserve/tests/mcpserve_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { PRELUDE_MAX = 4, PRELUDE_BYTES = 16, OP_BYTES = 8, OPS_MAX = 16, RAW_MAX = 512, KINDS = 10, PICKS = 4 };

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
static unsigned char packed[MENU_ARGS_ROOM];
static mcpserve_calls before;
static int64_t clock_us;

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t pick_count(uint8_t selector) {
    return counts[selector % (sizeof counts / sizeof counts[0])];
}

static evtest_rc fold_stored(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = clock_us, .stored = true};
    return evtest_kit_fold(bench_kit(), &event);
}

static void prelude_pending(const uint8_t *bytes) {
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
    pending.headers = bytes[8];
    memcpy(packed, &pending, sizeof pending);
    memcpy(packed + sizeof pending, email, email_bytes);
    (void)fold_stored(BENCH_PENDING, packed, (uint32_t)sizeof pending + email_bytes);
}

static void prelude_resumed(const uint8_t *bytes) {
    mcpserve_resumed resumed = {conns[bytes[1] % PICKS], pick_count(bytes[2]), bytes[3], {0}};
    if (bytes[3] < 128u) resumed.outcome = bytes[3] % 3u;
    require(fold_stored(BENCH_RESUMED, &resumed, sizeof resumed) == EVTEST_OK);
}

static void prelude_known(const uint8_t *bytes) {
    const char *email = emails[bytes[1] % PICKS];
    caller_known known = {conns[bytes[2] % PICKS], pick_count(bytes[3]), (uint16_t)strlen(email), 0};
    memcpy(packed, &known, sizeof known);
    memcpy(packed + sizeof known, email, known.email_bytes);
    require(fold_stored(BENCH_KNOWN, packed, (uint32_t)sizeof known + known.email_bytes) == EVTEST_OK);
}

static void prelude(const uint8_t *bytes) {
    if (bytes[0] % 3u == 0u) prelude_pending(bytes);
    if (bytes[0] % 3u == 1u) prelude_resumed(bytes);
    if (bytes[0] % 3u == 2u) prelude_known(bytes);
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
    require(bench_count(BENCH_SEND) <= (MCPSERVE_PARTS_MAX + 1u) * MCPSERVE_CALLS_MAX);
    require(lasts <= MCPSERVE_CALLS_MAX + 1u);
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
    memcpy(&before, calls, sizeof before);
    require(evtest_kit_refold(bench_kit()) == EVTEST_OK);
    require(memcmp(&before, bench_calls(), sizeof before) == 0);
    require(!evtest_kit_spoiled(bench_kit()));
}

static const char *body_of(const uint8_t *bytes, const uint8_t *rest, size_t rest_size) {
    size_t length = rest_size < RAW_MAX ? rest_size : RAW_MAX;
    if (bytes[3] < 224u) return bodies[bytes[3] % (sizeof bodies / sizeof bodies[0])];
    memcpy(raw, rest, length);
    raw[length] = '\0';
    return raw;
}

static evtest_rc step_http(const uint8_t *bytes, const uint8_t *rest, size_t rest_size) {
    bench_http http = bench_call(conns[bytes[1] % PICKS], emails[bytes[2] % PICKS], body_of(bytes, rest, rest_size));
    if (bytes[4] % 4u == 1u) http.check.identity = BENCH_IDENTITY_READER;
    if (bytes[4] % 4u == 2u) http.check.mode = BENCH_MODE_LOG;
    if (bytes[4] % 4u == 3u) http.check.present = 0;
    if (bytes[5] % 2u == 1u) http.version = bytes[5] < 128u ? "" : "2025-06-18";
    if (bytes[6] % 2u == 1u) http.method = bytes[6] < 128u ? "" : "tools/call";
    if (bytes[7] % 4u == 1u) {
        http.force_headers = 1;
        http.headers = (uint8_t)(bytes[7] >> 5);
    }
    return bench_step_http(&http);
}

static evtest_rc step_refused(const uint8_t *bytes) {
    caller_refused refused = {conns[bytes[1] % PICKS], 0, bytes[2], {0}};
    const char *email = emails[bytes[3] % PICKS];
    refused.email_bytes = (uint16_t)strlen(email);
    memcpy(packed, &refused, sizeof refused);
    memcpy(packed + sizeof refused, email, refused.email_bytes);
    bench_store(true);
    return bench_step_at(BENCH_CALLER_REFUSED, packed, (uint32_t)sizeof refused + refused.email_bytes, clock_us);
}

static uint64_t seq_of(const uint8_t *bytes) {
    const mcpserve_call *call = &bench_calls()->calls[bytes[1] % MCPSERVE_CALLS_MAX];
    if (bytes[2] % 4u == 0u) return call->envelope_seq;
    if (bytes[2] % 4u == 1u) return call->ask_seq;
    if (bytes[2] % 4u == 2u) return call->opened_seq;
    return bytes[3];
}

static evtest_rc route_back(const uint8_t *bytes) {
    ev_step_refused refused;
    memset(&refused, 0, sizeof refused);
    refused.origin_seq = seq_of(bytes);
    refused.reason = 1;
    refused.origin_system = BENCH_FRONT;
    return bench_fold(EV_KIND_STEP_REFUSED, &refused, sizeof refused);
}

static evtest_rc step_closed(const uint8_t *bytes) {
    http_closed closed = {conns[bytes[1] % PICKS], 0, HTTP_CLOSED_PEER_GONE, {0, 0, 0}};
    return bench_step_at(BENCH_CLOSED, &closed, sizeof closed, clock_us);
}

static evtest_rc operate(const uint8_t *bytes, const uint8_t *rest, size_t rest_size) {
    switch (bytes[0] % KINDS) {
    case 0:
    case 1:
        return step_http(bytes, rest, rest_size);
    case 2:
        clock_us += (int64_t)(bytes[1] % 4u) * BENCH_SECOND - (bytes[2] < 16u ? 3600 * (int64_t)BENCH_SECOND : 0);
        return bench_tick(pick_count(bytes[3]), bytes[4] < 8u ? INT64_MIN : clock_us);
    case 3:
        return bench_known(conns[bytes[1] % PICKS], 1u + bytes[2] % 3u, emails[bytes[3] % PICKS]);
    case 4:
        return step_refused(bytes);
    case 5:
        return step_closed(bytes);
    case 6:
        return bench_send_last(conns[bytes[1] % PICKS]);
    case 7:
        return route_back(bytes);
    case 8:
        return evtest_kit_start(bench_kit(), 2u + bytes[1], clock_us);
    default:
        bench_refuse(bytes[1] % 8u);
        return EVTEST_OK;
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t offset = 0;
    clock_us = bench_t0;
    require(bench_open());
    require(bench_known(0, 41, emails[0]) == EVTEST_OK);
    for (uint32_t record = 0; record < PRELUDE_MAX && offset + PRELUDE_BYTES <= size && data[offset] < 96u; record++) {
        prelude(data + offset);
        offset += PRELUDE_BYTES;
    }
    for (uint32_t op = 0; op < OPS_MAX && offset + OP_BYTES <= size; op++) {
        evtest_rc result = operate(data + offset, data + offset + OP_BYTES, size - offset - OP_BYTES);
        bench_store(false);
        require(result == EVTEST_OK || result == EVTEST_REFUSED || result == EVTEST_INVALID);
        if (result == EVTEST_OK) check_answers();
        check_calls();
        offset += OP_BYTES;
    }
    return 0;
}
