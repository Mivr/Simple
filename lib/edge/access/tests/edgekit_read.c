#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/edge/access/tests/edgekit.h"
#include "lib/fmt/httproute/httproute.h"
#include "lib/rt/evcat/evcat.h"

enum { EDGEKIT_TEXTS = 7, BAD_RC = 3 };

static const char *const admission_texts[EDGEKIT_TEXTS] = {
    "",
    "Refused: no signed-in caller. This server answers tool calls only for requests that pass its sign-in proxy.",
    "Refused: the server cannot check sign-ins right now. Try again in a minute.",
    "Refused: the sign-in has expired or is not valid yet. Sign in again, then retry.",
    "Refused: the sign-in carries no usable email address.",
    "Refused: this service token is not allowed here.",
    "Refused: this sign-in email is reserved for a service.",
};

typedef struct edgekit_cursor {
    const unsigned char *bytes;
    uint32_t len;
    uint32_t offset;
} edgekit_cursor;

static core_str_t take(edgekit_cursor *cursor, uint32_t bytes) {
    core_str_t part = {(const char *)cursor->bytes + cursor->offset, bytes};
    cursor->offset += bytes;
    return part;
}

static bool read_received(edgekit_cursor *cursor, edgekit_outcome *outcome) {
    const http_received *fixed = &outcome->received;
    uint32_t tail;
    memcpy(&outcome->received, cursor->bytes, sizeof outcome->received);
    tail = (uint32_t)fixed->path_bytes + fixed->kid_bytes + fixed->email_bytes + fixed->claim_bytes +
           fixed->version_bytes + fixed->method_bytes + fixed->name_bytes + fixed->body_bytes;
    if (cursor->len != HTTP_RECEIVED_BYTES + tail) {
        return false;
    }
    cursor->offset = HTTP_RECEIVED_BYTES;
    outcome->path = take(cursor, fixed->path_bytes);
    outcome->kid = take(cursor, fixed->kid_bytes);
    outcome->email = take(cursor, fixed->email_bytes);
    outcome->claim = take(cursor, fixed->claim_bytes);
    outcome->version = take(cursor, fixed->version_bytes);
    outcome->method = take(cursor, fixed->method_bytes);
    outcome->name = take(cursor, fixed->name_bytes);
    outcome->body = take(cursor, fixed->body_bytes);
    outcome->check = fixed->check;
    return true;
}

static bool read_refused(edgekit_cursor *cursor, edgekit_outcome *outcome) {
    const http_refused *fixed = &outcome->refused;
    memcpy(&outcome->refused, cursor->bytes, sizeof outcome->refused);
    if (cursor->len != HTTP_REFUSED_BYTES + (uint32_t)fixed->path_bytes + fixed->kid_bytes) {
        return false;
    }
    cursor->offset = HTTP_REFUSED_BYTES;
    outcome->path = take(cursor, fixed->path_bytes);
    outcome->kid = take(cursor, fixed->kid_bytes);
    outcome->check = fixed->check;
    return true;
}

static uint16_t route_status(const edgekit_outcome *outcome, uint8_t *allow) {
    const http_refused *fixed = &outcome->refused;
    httproute_row rows[HTTPROUTE_ROWS_MAX];
    httproute_table table = {0};
    uint16_t row = 0;
    *allow = 0;
    if (fixed->reason != HTTP_REFUSED_ENDPOINT) {
        return fixed->status;
    }
    memset(rows, 0, sizeof rows);
    if (!endpoints_route_table(edgekit_rows(), rows, &table) ||
        httproute_match(&table, outcome->path, fixed->verb, &row) != HTTPROUTE_NO_VERB) {
        return 404;
    }
    *allow = rows[row].verbs;
    return 405;
}

static void write_answer(edgekit_outcome *outcome) {
    core_buf_t answer;
    uint8_t allow = 0;
    uint16_t status = route_status(outcome, &allow);
    outcome->answer_bytes = 0;
    if (core_buf_init(&answer, outcome->answer, sizeof outcome->answer) &&
        httproute_write_bare(status, allow, &answer)) {
        outcome->answer_bytes = core_buf_len(&answer);
    }
}

bool edgekit_read(const unsigned char *event, uint32_t len, edge_rc returned, edgekit_outcome *outcome) {
    edgekit_cursor cursor = {event, len, 0};
    caller_parts parts;
    bool fine = returned == EDGE_NEED_MORE && len == 0;
    memset(outcome, 0, sizeof *outcome);
    outcome->returned = returned;
    outcome->len = len;
    if (returned == EDGE_RECEIVED && len >= HTTP_RECEIVED_BYTES) {
        fine = read_received(&cursor, outcome);
        parts = (caller_parts){outcome->kid, outcome->email, outcome->claim};
        outcome->admission = caller_admit(&outcome->check, &parts, core_str_from_cstr(edgekit_reader_email));
    } else if (returned == EDGE_REFUSED && len >= HTTP_REFUSED_BYTES) {
        fine = read_refused(&cursor, outcome);
        write_answer(outcome);
    }
    if (!fine) {
        outcome->returned = (edge_rc)BAD_RC;
    }
    return fine;
}

static uint64_t text_index(const caller_admission *admission) {
    for (uint64_t index = 0; index < EDGEKIT_TEXTS; index++) {
        if (core_str_eq(admission->refusal, core_str_from_cstr(admission_texts[index]))) {
            return index;
        }
    }
    return EDGEKIT_TEXTS;
}

static uint64_t part_kind(const edgekit_outcome *outcome) {
    return (outcome->email.len > 0 ? 1u : 0u) | (outcome->claim.len > 0 ? 2u : 0u);
}

static uint64_t pack_check(const caller_check *check) {
    uint64_t packed = check->present;
    packed = packed << 1 | check->checked;
    packed = packed << 4 | (check->verdict & 0xFu);
    packed = packed << 3 | (check->verdict_class & 0x7u);
    packed = packed << 2 | (check->mode & 0x3u);
    packed = packed << 2 | (check->identity & 0x3u);
    return packed << 2 | (check->times & 0x3u);
}

uint64_t edgekit_pack(const edgekit_outcome *outcome) {
    bool received = outcome->returned == EDGE_RECEIVED;
    uint64_t verb = received ? outcome->received.verb : outcome->refused.verb;
    uint64_t packed = (uint64_t)outcome->returned & 0x3u;
    packed = packed << 3 | (received ? 0u : outcome->refused.reason & 0x7u);
    packed = packed << 10 | (received ? 0u : outcome->refused.status & 0x3FFu);
    packed = packed << 16 | pack_check(&outcome->check);
    packed = packed << 4 | (verb & 0xFu);
    packed = packed << 1 | (outcome->kid.len > 0 ? 1u : 0u);
    packed = packed << 2 | part_kind(outcome);
    packed = packed << 1 | (outcome->path.len > 0 ? 1u : 0u);
    packed = packed << 3 | (received ? outcome->admission.kind & 0x7u : 0u);
    return packed << 3 | (received ? text_index(&outcome->admission) & 0x7u : 0u);
}

bool edgekit_valid(const edgekit_outcome *outcome) {
    const ev_entry *entry = outcome->returned == EDGE_RECEIVED ? &http_received_entry : &http_refused_entry;
    const unsigned char *event = edgekit_event();
    if (outcome->returned == EDGE_NEED_MORE) {
        return outcome->len == 0;
    }
    return evcat_layout(entry, event, outcome->len) == EVCAT_VALID && evcat_values(entry, event, outcome->len) == EVCAT_VALID;
}
