#include <string.h>

#include "lib/fmt/cred/src/cred_internal.h"
#include "lib/fmt/hmac/hmac.h"
#include "lib/fmt/pct/pct.h"

static cred_rc apply_hmac(cred_area *area, const cred_frame *frame) {
    unsigned char *base = area->bytes;
    uint64_t key_bytes = frame->middle - frame->start;
    uint64_t message_bytes = area->end - frame->middle;
    if (area->room - area->end < CRED_MAC_BYTES || area->most < CRED_MAC_BYTES) {
        return CRED_TOO_LONG;
    }
    if (!hmac_sha256(base + frame->start, key_bytes, base + frame->middle, message_bytes, base + area->end)) {
        return CRED_MALFORMED;
    }
    memmove(base + frame->start, base + area->end, CRED_MAC_BYTES);
    area->end = frame->start + CRED_MAC_BYTES;
    return CRED_OK;
}

static cred_rc apply_hex_decode(cred_area *area, const cred_frame *frame) {
    uint64_t decoded = 0;
    if (!cred_hex_decode(area->bytes + frame->start, area->end - frame->start, &decoded)) {
        return CRED_MALFORMED;
    }
    area->end = frame->start + decoded;
    return CRED_OK;
}

static cred_rc apply_truncate(cred_area *area, const cred_frame *frame) {
    if (area->end - frame->start > frame->bytes) {
        area->end = frame->start + frame->bytes;
    }
    return CRED_OK;
}

static bool encode(uint8_t kind, core_str_t input, core_buf_t *sink) {
    switch (kind) {
    case CRED_BASE64:
        cred_base64(input, false, sink);
        return true;
    case CRED_BASE64URL:
        cred_base64(input, true, sink);
        return true;
    case CRED_HEX_UPPER:
        cred_hex_upper(input, sink);
        return true;
    case CRED_JSON_STRING:
        return cred_json_string(input, sink);
    case CRED_PERCENT:
        return url_pct_encode(sink, input) != URL_E_ARG;
    default:
        return false;
    }
}

static cred_rc apply_encoder(cred_area *area, const cred_frame *frame) {
    core_buf_t sink;
    uint64_t limit = area->room - area->end;
    core_str_t input = {(const char *)area->bytes + frame->start, area->end - frame->start};
    if (limit > area->most) {
        limit = area->most;
    }
    if (!core_buf_init(&sink, (char *)area->bytes + area->end, limit + 1) || !encode(frame->kind, input, &sink)) {
        return CRED_MALFORMED;
    }
    if (core_buf_overflow(&sink)) {
        return CRED_TOO_LONG;
    }
    memmove(area->bytes + frame->start, area->bytes + area->end, core_buf_len(&sink));
    area->end = frame->start + core_buf_len(&sink);
    return CRED_OK;
}

cred_rc cred_apply(cred_area *area, const cred_frame *frame) {
    switch (frame->kind) {
    case CRED_GROUP:
        return area->end - frame->start > area->most ? CRED_TOO_LONG : CRED_OK;
    case CRED_HMAC_SHA256:
        return apply_hmac(area, frame);
    case CRED_HEX_DECODE:
        return apply_hex_decode(area, frame);
    case CRED_TRUNCATE:
        return apply_truncate(area, frame);
    default:
        return apply_encoder(area, frame);
    }
}
