#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/https/tests/fuzz.h"

enum {
    OPERATIONS_MAX = 16,
    RAW_MOST = 200,
    BURST_MOST = 12,
    FRAGMENT_COUNT = 10,
    HOST_COUNT = 5,
    NUMBER_MOST = 2000000000
};

typedef struct fuzz_bytes {
    const uint8_t *data;
    size_t size;
    size_t position;
} fuzz_bytes;

typedef struct taking {
    const unsigned char *payload;
    uint32_t len;
    uint16_t kind;
    bool again;
} taking;

static const char *const HOSTS[HOST_COUNT] = {"alpha.example", "beta.example", "ALPHA.example", "gamma.example",
                                              "delta.example"};

static const char *const FRAGMENTS[FRAGMENT_COUNT] = {"alpha-to", "ken-0123", "client-o", "3cr3t-tw", "ABCDEF0123",
                                                      "141421356237", "\\u0061lpha-tok", "{\"access_token\":\"",
                                                      "\",\"msg\":\"", "\",\"n\":12}"};

static fx_template path_part;
static fx_template auth_part;
static fx_template capture_part;
static fx_template body_part;
static unsigned char payload[FX_PAYLOAD_BYTES];
static bool prepared;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static uint16_t bit(uint8_t outcome) {
    return (uint16_t)(1u << outcome);
}

static uint8_t next_byte(fuzz_bytes *bytes) {
    if (bytes->position >= bytes->size) return 0;
    return bytes->data[bytes->position++];
}

static uint32_t next_word(fuzz_bytes *bytes) {
    uint32_t value = 0;
    for (uint32_t index = 0; index < 4; index++) value = value << 8 | next_byte(bytes);
    return value;
}

static uint16_t kind_of(uint8_t choice) {
    if ((choice >> 3) % 8u == 7u) return STRAY_REQUEST;
    return (choice >> 3) % 8u < 4u ? FIRST_REQUEST : SECOND_REQUEST;
}

static uint8_t auth_needs(uint8_t choice, bool *taken, bool *missing) {
    fx_template_begin(&auth_part);
    if (choice % 5u == 1u) {
        cred_put_literal(&auth_part.writer, https_fx_text("Bearer "));
        cred_put_name(&auth_part.writer, CRED_SECRET, https_fx_text("ALPHA_TOKEN"));
        return 1u;
    }
    if (choice % 5u == 2u) {
        cred_open(&auth_part.writer, CRED_BASE64, 0);
        cred_open(&auth_part.writer, CRED_GROUP, 0);
        cred_put_name(&auth_part.writer, CRED_SECRET, https_fx_text("CLIENT_ID"));
        cred_put_name(&auth_part.writer, CRED_SECRET, https_fx_text("CLIENT_SECRET"));
        cred_close(&auth_part.writer);
        cred_close(&auth_part.writer);
        return 6u;
    }
    *taken = choice % 5u == 3u;
    *missing = choice % 5u == 4u;
    if (*taken) cred_put_name(&auth_part.writer, CRED_TAKEN, https_fx_text("access_token"));
    if (*missing) cred_put_name(&auth_part.writer, CRED_SECRET, https_fx_text("MISSING_KEY"));
    return 0;
}

static core_str_t capture_rules(uint8_t choice) {
    fx_template_begin(&capture_part);
    if (choice % 2u == 0u) return fx_template_end(&capture_part);
    cred_put_name(&capture_part.writer, CRED_TAKEN, https_fx_text("access_token"));
    cred_put_plain(&capture_part.writer, CRED_PLAIN_TEXT, 16, https_fx_text("msg"));
    cred_put_plain(&capture_part.writer, CRED_PLAIN_NUMBER, NUMBER_MOST, https_fx_text("n"));
    return fx_template_end(&capture_part);
}

static uint8_t body_needs(uint8_t choice) {
    fx_template_begin(&body_part);
    if (choice % 3u == 1u) {
        cred_put_literal(&body_part.writer, https_fx_text("key="));
        cred_open(&body_part.writer, CRED_PERCENT, 0);
        cred_put_name(&body_part.writer, CRED_SECRET, https_fx_text("CLIENT_SECRET"));
        cred_close(&body_part.writer);
        return 4u;
    }
    if (choice % 3u == 2u) cred_put_literal(&body_part.writer, https_fx_text("{\"id\":\"x\"}"));
    return 0;
}

static uint8_t path_needs(fx_call *call, uint8_t shape) {
    if ((shape & 0x10u) == 0) return 0;
    fx_template_begin(&path_part);
    cred_put_literal(&path_part.writer, https_fx_text("/v1/"));
    cred_put_name(&path_part.writer, CRED_SECRET, https_fx_text("DIGIT_ID"));
    call->path = fx_template_end(&path_part);
    return 16u;
}

static uint8_t fill_of(uint8_t needs, uint8_t host, bool taken, bool missing) {
    if (missing || (needs & (uint8_t)~fz_held(host)) != 0) return FZ_FILL_FAILS;
    return taken ? FZ_FILL_UNKNOWN : FZ_FILL_OK;
}

static fx_call generated(fuzz_bytes *bytes, fz_queued *entry) {
    static const uint32_t answer_most[8] = {0, HTTPS_INLINE_MAX + 100u, 70000, 0, 1, HTTPS_INLINE_MAX, 66000, UINT32_MAX};
    uint8_t shape = next_byte(bytes);
    bool taken = false;
    bool missing = false;
    fx_call call = fx_get(HOSTS[shape % HOST_COUNT], entry->go_seq);
    uint8_t needs = path_needs(&call, shape);
    call.method = https_fx_text(shape & 0x80u ? "POST" : "GET");
    call.budget_ms = next_word(bytes);
    call.answer_max = answer_most[(shape >> 1) & 7u];
    call.to_blob = (shape & 0x71u) == 0x71u ? 1u : 0u;
    needs = (uint8_t)(needs | auth_needs(next_byte(bytes), &taken, &missing));
    call.auth = fx_template_end(&auth_part);
    call.capture = capture_rules(next_byte(bytes));
    needs = (uint8_t)(needs | body_needs(next_byte(bytes)));
    call.body = fx_template_end(&body_part);
    entry->host = fz_host_index(call.host);
    entry->fill = fill_of(needs, entry->host, taken, missing);
    return call;
}

static void take(const taking *offer, fz_queued *entry) {
    bool holding = drv_inlet_holding(&fx_driver.inlet);
    fz_require(fx_take_bytes(offer->kind, offer->payload, offer->len, offer->again));
    if (offer->len < OUTCALL_REQUEST_BYTES || offer->len > HTTPS_REQUEST_MAX || offer->kind == STRAY_REQUEST) return;
    entry->subsystem = offer->kind == FIRST_REQUEST ? FIRST : SECOND;
    entry->taken_ms = fz_now();
    if (!offer->again && fz_state.count < HTTPS_QUEUE) {
        fz_queue_push(entry);
        return;
    }
    if (holding) return;
    if (offer->again) fz_expect(entry, bit(HTTPS_AGAIN), 1, 0);
    else fz_expect(entry, bit(HTTPS_BUSY), 0, 0);
}

static bool takes_left(void) {
    return fz_state.next_seq <= FZ_TAKES_MOST;
}

static void take_generated(fuzz_bytes *bytes, uint8_t operation) {
    fz_queued entry;
    fx_call call;
    taking offer = {.payload = payload, .kind = kind_of(operation), .again = (operation & 0x70u) == 0x70u};
    if (!takes_left()) return;
    memset(&entry, 0, sizeof entry);
    entry.go_seq = fz_state.next_seq++;
    call = generated(bytes, &entry);
    offer.len = https_fx_request(&call, payload);
    take(&offer, &entry);
}

static uint8_t raw_fill(const unsigned char *bytes, uint32_t len, uint8_t *host) {
    outcall_request fixed;
    uint64_t tail;
    if (len < OUTCALL_REQUEST_BYTES) return FZ_MALFORMED;
    memcpy(&fixed, bytes, sizeof fixed);
    tail = (uint64_t)fixed.method_bytes + fixed.host_bytes + fixed.path_bytes + fixed.type_bytes;
    tail += (uint64_t)fixed.auth_bytes + fixed.capture_bytes + fixed.body_bytes;
    if (fixed.method_bytes == 0 || fixed.method_bytes > OUTCALL_METHOD_MAX) return FZ_MALFORMED;
    if (fixed.host_bytes == 0 || fixed.host_bytes > OUTCALL_HOST_MAX || tail != len - OUTCALL_REQUEST_BYTES) return FZ_MALFORMED;
    *host = fz_host_index((core_str_t){(const char *)bytes + OUTCALL_REQUEST_BYTES + fixed.method_bytes, fixed.host_bytes});
    return FZ_FILL_UNKNOWN;
}

static void take_raw(fuzz_bytes *bytes, uint8_t operation) {
    fz_queued entry;
    taking offer = {.payload = payload, .len = next_byte(bytes) % RAW_MOST, .kind = kind_of(operation),
                    .again = (operation & 0x70u) == 0x70u};
    if (!takes_left()) return;
    memset(&entry, 0, sizeof entry);
    entry.host = FZ_NO_HOST;
    for (uint32_t index = 0; index < offer.len; index++) payload[index] = next_byte(bytes);
    entry.go_seq = fz_state.next_seq++;
    if (offer.len >= 2 * sizeof entry.go_seq) memcpy(payload + sizeof entry.go_seq, &entry.go_seq, sizeof entry.go_seq);
    entry.fill = raw_fill(payload, offer.len, &entry.host);
    take(&offer, &entry);
}

static void take_burst(fuzz_bytes *bytes) {
    uint8_t count = (uint8_t)(next_byte(bytes) % BURST_MOST + 1u);
    for (uint8_t index = 0; index < count && takes_left(); index++) {
        uint8_t choice = next_byte(bytes);
        fz_queued entry = {.go_seq = fz_state.next_seq++, .fill = FZ_FILL_OK};
        fx_call call = fx_get(HOSTS[choice % HOST_COUNT], entry.go_seq);
        taking offer = {.payload = payload, .kind = kind_of(choice), .again = false};
        entry.host = fz_host_index(call.host);
        offer.len = https_fx_request(&call, payload);
        take(&offer, &entry);
    }
}

static size_t put_body(size_t used, const char *text) {
    size_t len = strlen(text);
    if (used + len > FZ_BODY_MOST) return used;
    memcpy(fz_next.body + used, text, len);
    return used + len;
}

static size_t structured(fuzz_bytes *bytes) {
    static const char *const TOKENS[4] = {"tok-1234567", "alpha-token-0123456789-wxyz", "abcdef0123456789abcd", "x"};
    static const char *const MESSAGES[5] = {"hello", "client-one", "s3cr3t-two-x", "\\u0063lient-one", "client-o"};
    static const char *const NUMBERS[4] = {"42", "141421356237", "4294967296", "-1"};
    uint8_t choice = next_byte(bytes);
    size_t used = put_body(0, "{\"access_token\":\"");
    used = put_body(put_body(used, TOKENS[choice % 4u]), "\",\"msg\":\"");
    used = put_body(put_body(used, MESSAGES[(choice >> 2) % 5u]), "\",\"n\":");
    return put_body(put_body(used, NUMBERS[(choice >> 5) % 4u]), "}");
}

static size_t composed(fuzz_bytes *bytes) {
    size_t used = 0;
    uint8_t pieces = next_byte(bytes) % 24u;
    for (uint8_t piece = 0; piece < pieces && used < FZ_BODY_MOST; piece++) {
        uint8_t choice = next_byte(bytes);
        if (choice >= 0xC0u) fz_next.body[used++] = choice;
        else used = put_body(used, FRAGMENTS[choice % FRAGMENT_COUNT]);
    }
    return used;
}

static uint8_t outcome_of(uint8_t stage, uint8_t choice) {
    static const uint8_t ANSWERS[12] = {HTTPS_ANSWERED, HTTPS_ANSWERED, HTTPS_ANSWERED, HTTPS_ANSWERED, HTTPS_ANSWERED,
                                        HTTPS_TOO_LARGE, HTTPS_BAD_ANSWER, HTTPS_NO_SECRET, HTTPS_BUSY, HTTPS_NO_ROOM,
                                        HTTPS_AGAIN, HTTPS_AGAIN + 1u};
    static const uint8_t READS[3] = {HTTPS_UNREACHABLE, HTTPS_TLS, HTTPS_TIMEOUT};
    if (stage == FZ_WRITE) return choice & 1u ? HTTPS_TIMEOUT : HTTPS_UNREACHABLE;
    if (stage == FZ_READ) return READS[choice % 3u];
    return stage == FZ_ANSWER ? ANSWERS[choice % 12u] : HTTPS_UNREACHABLE;
}

static void script_from(fuzz_bytes *bytes, bool detailed) {
    uint8_t shape = next_byte(bytes);
    uint8_t extra = next_byte(bytes);
    memset(&fz_next, 0, offsetof(fz_script, body));
    fz_next.stage = detailed && shape % 8u < 4u ? shape % 8u : FZ_ANSWER;
    fz_next.outcome = detailed ? outcome_of(fz_next.stage, extra) : HTTPS_ANSWERED;
    fz_next.reported = detailed ? (uint8_t)((shape >> 3) % 3u) : 1u;
    fz_next.offset_choice = (uint8_t)(shape >> 5);
    fz_next.offset_word = next_word(bytes);
    fz_next.status = (uint16_t)(next_word(bytes) % 700u);
    fz_next.retry_after_s = detailed ? next_word(bytes) : 0u;
    fz_next.claimed_len = detailed && (extra & 0xC0u) == 0xC0u ? (size_t)next_word(bytes) : 0u;
    fz_next.body_len = extra & 0x20u ? structured(bytes) : composed(bytes);
    fz_next.advance_ms = next_byte(bytes);
}

static uint16_t answer_outcomes(void) {
    if (fz_wire.stage == FZ_CONNECT) return bit(HTTPS_UNREACHABLE);
    if (fz_wire.stage == FZ_HANDSHAKE) return bit(HTTPS_TLS);
    if (fz_wire.stage != FZ_ANSWER) return bit(fz_wire.outcome);
    if (fz_wire.outcome == HTTPS_ANSWERED) {
        return (uint16_t)(bit(HTTPS_ANSWERED) | bit(HTTPS_TOO_LARGE) | bit(HTTPS_BAD_ANSWER) | bit(HTTPS_NO_ROOM));
    }
    return fz_wire.outcome == HTTPS_TOO_LARGE ? bit(HTTPS_TOO_LARGE) : bit(HTTPS_BAD_ANSWER);
}

static void expect_exchange(const fz_queued *entry) {
    uint8_t runs = 0;
    if (fz_wire.stage == FZ_ANSWER) {
        runs = fz_runs(fz_next.body, fz_wire.delivered, fz_held(entry->host));
        fz_state.echoed = (uint8_t)(fz_state.echoed | fz_echoes(fz_next.body, fz_wire.delivered));
    }
    fz_expect(entry, answer_outcomes(), fz_wire.sent > 0 ? 1u : 0u, runs != 0 ? 1u : 0u);
}

static void settle(const fz_queued *entry, uint64_t now, bool called) {
    bool late = now - entry->taken_ms >= FZ_START_BY_MS;
    bool unfilled = entry->fill == FZ_FILL_FAILS || (entry->fill == FZ_FILL_UNKNOWN && !called);
    if (entry->fill == FZ_MALFORMED || late || unfilled) {
        fz_require(!called);
        fz_expect(entry, entry->fill != FZ_MALFORMED && late ? bit(HTTPS_TIMEOUT) : bit(HTTPS_NO_SECRET), 0, 0);
        return;
    }
    fz_require(called);
    expect_exchange(entry);
}

static void turn(void) {
    bool serves = fz_state.count > 0 && (!drv_inlet_holding(&fx_driver.inlet) || https_fx_queued() < FX_INBOX_INPUTS);
    uint64_t now = fz_now();
    uint32_t calls = fz_wire.calls;
    fz_queued entry;
    https_fx_turn();
    if (!serves) {
        fz_require(fz_wire.calls == calls);
        return;
    }
    entry = fz_queue_pop();
    settle(&entry, now, fz_wire.calls != calls);
}

static void approach(fuzz_bytes *bytes) {
    uint64_t now = fz_now();
    uint64_t target;
    if (fz_state.count == 0) return;
    target = fz_state.queue[fz_state.first].taken_ms + FZ_START_BY_MS - 1u + next_byte(bytes) % 3u;
    if (target > now) simclock_advance(&https_fx_clock, target - now);
}

static void apply(fuzz_bytes *bytes) {
    uint8_t operation = next_byte(bytes);
    if (operation % 8u == 0u) take_generated(bytes, operation);
    else if (operation % 8u == 1u) take_raw(bytes, operation);
    else if (operation % 8u == 2u || operation % 8u == 3u) {
        script_from(bytes, operation % 8u == 2u);
        turn();
    } else if (operation % 8u == 4u) {
        simclock_advance(&https_fx_clock, (uint64_t)next_byte(bytes) * 40u);
    } else if (operation % 8u == 5u) {
        approach(bytes);
    } else if (operation % 8u == 6u) {
        fz_require(https_fx_run());
    } else {
        take_burst(bytes);
    }
}

static void check_operation(void) {
    fz_require(evhost_is_open(&https_fx_host) && fx_driver.count <= HTTPS_QUEUE && fx_driver.count == fz_state.count);
    fz_require(fx_driver.index.mixed == 0 && fx_driver.index.digits == 0 && fx_driver.index.state == CRED_INDEX_OPEN);
}

static void flush(void) {
    for (uint32_t round = 0; round < 4u; round++) {
        fz_require(https_fx_run());
        if (!drv_inlet_holding(&fx_driver.inlet)) return;
        memset(&fz_next, 0, offsetof(fz_script, body));
        fz_next.stage = FZ_CONNECT;
        turn();
        check_operation();
    }
    fz_require(false);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_bytes bytes = {.data = data, .size = size, .position = 0};
    uint16_t bindings = (uint16_t)(next_byte(&bytes) << 8);
    bindings = (uint16_t)(bindings | next_byte(&bytes));
    if (!prepared) fz_prepare();
    prepared = true;
    fz_begin(bindings);
    for (uint32_t count = 0; count < OPERATIONS_MAX && bytes.position < bytes.size; count++) {
        apply(&bytes);
        check_operation();
    }
    flush();
    fz_end();
    return 0;
}
