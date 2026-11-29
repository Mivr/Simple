#include <string.h>

#include "systems/club/feedback/requests/src/requests_internal.h"

enum { CONTROL_LAST = 0x1F, DELETE = 0x7F, TAB = 0x09, LINE_FEED = 0x0A };

static size_t utf8_sequence_length(const uint8_t *p, size_t n) {
    uint8_t lo = 0x80, hi = 0xBF;
    size_t len, i;
    if (p[0] < 0x80) return 1;
    if (p[0] >= 0xC2 && p[0] <= 0xDF) {
        len = 2;
    } else if (p[0] >= 0xE0 && p[0] <= 0xEF) {
        len = 3;
        if (p[0] == 0xE0) lo = 0xA0;
        if (p[0] == 0xED) hi = 0x9F;
    } else if (p[0] >= 0xF0 && p[0] <= 0xF4) {
        len = 4;
        if (p[0] == 0xF0) lo = 0x90;
        if (p[0] == 0xF4) hi = 0x8F;
    } else {
        return 0;
    }
    if (len > n || p[1] < lo || p[1] > hi) return 0;
    for (i = 2; i < len; i++) {
        if (p[i] < 0x80 || p[i] > 0xBF) return 0;
    }
    return len;
}

static bool is_forbidden_control(uint8_t c, bool breaks_allowed) {
    if (breaks_allowed && (c == TAB || c == LINE_FEED)) return false;
    return c <= CONTROL_LAST || c == DELETE;
}

bool requests_text_ok(const char *text, size_t n, bool breaks_allowed) {
    const uint8_t *p = (const uint8_t *)text;
    size_t at = 0;
    while (at < n) {
        size_t len;
        if (is_forbidden_control(p[at], breaks_allowed)) return false;
        len = utf8_sequence_length(p + at, n - at);
        if (len == 0) return false;
        at += len;
    }
    return true;
}

bool requests_all_zero(const void *bytes, size_t n) {
    const uint8_t *p = bytes;
    size_t i;
    for (i = 0; i < n; i++) {
        if (p[i] != 0) return false;
    }
    return true;
}

size_t requests_room(size_t declared, size_t capacity) {
    return declared < capacity ? declared : capacity;
}

uint32_t requests_known_count(const requests_slice_t *s) {
    return s->n_requests < REQUESTS_CAP ? s->n_requests : REQUESTS_CAP;
}

void requests_reply(rx_emit_t *out, const ev_t *cmd, uint16_t type, const void *payload, size_t n) {
    ev_t fact;
    if (!ev_put(&fact, requests_row(type), payload, n)) return;
    fact.h.corr = cmd->h.corr;
    fact.h.mono_ms = cmd->h.mono_ms;
    if (out->ev != NULL && out->n < out->cap) {
        out->ev[out->n++] = fact;
    } else if (out->n <= out->cap && out->cap < UINT8_MAX) {
        out->n = (uint8_t)(out->cap + 1u);
    }
}

void requests_refuse(rx_emit_t *out, const ev_t *cmd, uint32_t subject, uint8_t reason, uint8_t field) {
    requests_rejected_t r;
    memset(&r, 0, sizeof r);
    r.subject = subject;
    r.command = cmd->h.type;
    r.reason = reason;
    r.field = field;
    requests_reply(out, cmd, REQUESTS_REJECTED, &r, sizeof r);
}
