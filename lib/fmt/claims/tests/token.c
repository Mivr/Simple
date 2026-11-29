#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/fmt/claims/claims.h"

enum {
    TOKEN_ROOM = CLAIMS_TOKEN_MAX + 64,
    JSON_ROOM = CLAIMS_TOKEN_MAX,
    GROUP_BYTES = 3,
    BYTE_BITS = 8,
    SEXTET_BITS = 6,
    FIRST_SEXTET_SHIFT = 18,
    SEXTET_MASK = 0x3F
};

core_str_t tk_s(const char *text);
core_str_t tk_encode(core_str_t bytes, char *out, size_t cap);
core_str_t tk_token(core_str_t header, core_str_t payload);
core_str_t tk_example(void);
core_str_t tk_with_payload(const char *payload);
core_str_t tk_nested(size_t arrays);

static char g_token[TOKEN_ROOM];
static char g_json[JSON_ROOM];

static const char k_alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

core_str_t tk_s(const char *text) { return core_str_from_cstr(text); }

static uint32_t group_bits(core_str_t bytes, size_t start, size_t taken) {
    uint32_t bits = 0;
    for (size_t slot = 0; slot < GROUP_BYTES; slot++) {
        bits = (bits << BYTE_BITS) | (slot < taken ? (uint8_t)bytes.ptr[start + slot] : 0u);
    }
    return bits;
}

core_str_t tk_encode(core_str_t bytes, char *out, size_t cap) {
    size_t written = 0;
    for (size_t start = 0; start < bytes.len; start += GROUP_BYTES) {
        size_t taken = bytes.len - start < GROUP_BYTES ? bytes.len - start : GROUP_BYTES;
        uint32_t bits = group_bits(bytes, start, taken);
        for (size_t slot = 0; slot <= taken && written < cap; slot++) {
            out[written++] = k_alphabet[(bits >> (FIRST_SEXTET_SHIFT - SEXTET_BITS * slot)) & SEXTET_MASK];
        }
    }
    return (core_str_t){out, written};
}

static size_t append(size_t end, core_str_t text) {
    size_t room = TOKEN_ROOM - end;
    size_t taken = text.len < room ? text.len : room;
    memcpy(g_token + end, text.ptr, taken);
    return end + taken;
}

core_str_t tk_token(core_str_t header, core_str_t payload) {
    size_t end = tk_encode(header, g_token, TOKEN_ROOM).len;
    end = append(end, tk_s("."));
    end += tk_encode(payload, g_token + end, TOKEN_ROOM - end).len;
    end = append(end, tk_s(".c2lnbmF0dXJl"));
    return (core_str_t){g_token, end};
}

core_str_t tk_example(void) {
    return tk_token(tk_s("{\"alg\":\"RS256\",\"kid\":\"k1\"}"),
                    tk_s("{\"email\":\"ana@example.org\",\"iss\":\"https://team.example.org\"}"));
}

core_str_t tk_with_payload(const char *payload) { return tk_token(tk_s("{\"alg\":\"none\"}"), tk_s(payload)); }

static size_t repeat(size_t end, char byte, size_t count) {
    for (size_t done = 0; done < count && end < JSON_ROOM - 1; done++) {
        g_json[end++] = byte;
    }
    return end;
}

core_str_t tk_nested(size_t arrays) {
    core_str_t head = tk_s("{\"email\":\"deep@example.org\",\"d\":");
    size_t end = head.len;
    memcpy(g_json, head.ptr, head.len);
    end = repeat(end, '[', arrays);
    end = repeat(end, ']', arrays);
    g_json[end++] = '}';
    return tk_token(tk_s("{}"), (core_str_t){g_json, end});
}
