#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/https/tests/fuzz.h"

fz_script fz_next;
fz_seen fz_wire;

void fz_require(bool holds) {
    if (!holds) abort();
}

uint64_t fz_now(void) {
    return simclock_port(&https_fx_clock).ops->now_ms(&https_fx_clock);
}

static size_t wire_bytes(const https_wire *wire) {
    size_t sum = wire->method.len + wire->host.len + wire->path.len + wire->content_type.len;
    return sum + wire->authorization.len + wire->body.len + FZ_FRAMING_BYTES;
}

static size_t write_offset(const fz_script *script, size_t total) {
    if (script->offset_choice % 5u == 0u) return 0;
    if (script->offset_choice % 5u == 1u) return 1;
    if (script->offset_choice % 5u == 2u) return total - 1u;
    if (script->offset_choice % 5u == 3u) return total / 2u;
    return script->offset_word % total;
}

static https_outcome answered(const fz_script *script, const https_exchange *exchange, https_reply *reply) {
    size_t len = script->body_len < exchange->capacity ? script->body_len : exchange->capacity;
    if (len > 0) memcpy(exchange->answer, script->body, len);
    fz_wire.sent = fz_wire.wire_bytes;
    fz_wire.delivered = len;
    reply->status = script->status;
    reply->exchanged = script->reported;
    reply->retry_after_s = script->retry_after_s;
    reply->body_len = script->claimed_len > 0 ? script->claimed_len : len;
    return (https_outcome)script->outcome;
}

static https_outcome failed(const fz_script *script, https_reply *reply) {
    if (script->stage == FZ_CONNECT || script->stage == FZ_HANDSHAKE) fz_wire.sent = 0;
    else if (script->stage == FZ_WRITE) fz_wire.sent = write_offset(script, fz_wire.wire_bytes);
    else fz_wire.sent = fz_wire.wire_bytes;
    reply->exchanged = fz_wire.sent > 0 ? 1u : 0u;
    if (script->stage == FZ_CONNECT) return HTTPS_UNREACHABLE;
    if (script->stage == FZ_HANDSHAKE) return HTTPS_TLS;
    return (https_outcome)script->outcome;
}

static https_outcome exchanged(void *context, const https_exchange *exchange, https_reply *reply) {
    const fz_script *script = context;
    fz_wire.calls++;
    fz_wire.stage = script->stage;
    fz_wire.outcome = script->outcome;
    fz_wire.wire_bytes = wire_bytes(exchange->wire);
    fz_wire.delivered = 0;
    simclock_advance(&https_fx_clock, script->advance_ms);
    if (script->stage == FZ_ANSWER) return answered(script, exchange, reply);
    return failed(script, reply);
}

https_transport fz_transport(void) {
    return (https_transport){.context = &fz_next, .exchange = exchanged};
}
