#include <string.h>

#include "lib/edge/tokencheck/tests/edgefx.h"

enum { GROUP_BYTES = 3, SEXTET_BITS = 6, SEXTET_MASK = 0x3F, BYTE_BITS = 8 };

static const char url_alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

static char g_edit[EDGEFX_EDIT_ROOM];
static size_t g_edit_len;
static char g_tail[EDGEFX_EDIT_ROOM];
static char g_encoded[EDGEFX_EDIT_ROOM];

void edgefx_begin(edgefx_token_t token) {
    core_str_t text = edgefx_token(token);
    memcpy(g_edit, text.ptr, text.len);
    g_edit_len = text.len;
}

core_str_t edgefx_edited(void) { return (core_str_t){g_edit, g_edit_len}; }

static size_t dot_after(core_str_t text, size_t from) {
    for (size_t index = from; index < text.len; index++) {
        if (text.ptr[index] == '.') {
            return index;
        }
    }
    return text.len;
}

static core_str_t segment_of(core_str_t text, edgefx_segment_t segment) {
    size_t first = dot_after(text, 0);
    size_t second = dot_after(text, first + 1);
    if (segment == EDGEFX_HEADER) {
        return (core_str_t){text.ptr, first};
    }
    if (segment == EDGEFX_PAYLOAD) {
        return (core_str_t){text.ptr + first + 1, second - first - 1};
    }
    return (core_str_t){text.ptr + second + 1, text.len - second - 1};
}

core_str_t edgefx_segment(edgefx_token_t token, edgefx_segment_t segment) {
    return segment_of(edgefx_token(token), segment);
}

void edgefx_append(core_str_t text) {
    size_t room = sizeof g_edit - g_edit_len;
    size_t count = text.len < room ? text.len : room;
    memcpy(g_edit + g_edit_len, text.ptr, count);
    g_edit_len += count;
}

void edgefx_set_byte(size_t index, char byte) {
    if (index < g_edit_len) {
        g_edit[index] = byte;
    }
}

void edgefx_truncate(size_t len) { g_edit_len = len < g_edit_len ? len : g_edit_len; }

void edgefx_replace(edgefx_segment_t segment, core_str_t text) {
    core_str_t old = segment_of(edgefx_edited(), segment);
    size_t start = (size_t)(old.ptr - g_edit);
    size_t tail = g_edit_len - start - old.len;
    memcpy(g_tail, old.ptr + old.len, tail);
    g_edit_len = start;
    edgefx_append(text);
    edgefx_append((core_str_t){g_tail, tail});
}

static void put_group(size_t *len, const uint8_t *bytes, size_t count) {
    uint32_t bits = 0;
    for (size_t index = 0; index < GROUP_BYTES; index++) {
        bits = (bits << BYTE_BITS) | (index < count ? bytes[index] : 0u);
    }
    for (size_t index = 0; index < count + 1; index++) {
        size_t shift = (GROUP_BYTES * BYTE_BITS) - SEXTET_BITS * (index + 1);
        g_encoded[(*len)++] = url_alphabet[(bits >> shift) & SEXTET_MASK];
    }
}

static core_str_t encoded(const uint8_t *raw, size_t len) {
    size_t written = 0;
    for (size_t index = 0; index < len && written + GROUP_BYTES + 1 <= sizeof g_encoded; index += GROUP_BYTES) {
        put_group(&written, raw + index, len - index < GROUP_BYTES ? len - index : GROUP_BYTES);
    }
    return (core_str_t){g_encoded, written};
}

void edgefx_replace_raw(edgefx_segment_t segment, const uint8_t *raw, size_t len) {
    edgefx_replace(segment, encoded(raw, len));
}
