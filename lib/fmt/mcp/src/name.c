#include <string.h>

#include "lib/fmt/mcp/src/internal.h"

enum { B64_QUANTUM = 4, B64_BYTES = 3, B64_NOT_A_DIGIT = -1 };

static const core_str_t k_b64_open = {"=?base64?", 9};
static const core_str_t k_b64_close = {"?=", 2};

static bool is_base64_wrapped(core_str_t h) {
    size_t frame = k_b64_open.len + k_b64_close.len;
    if (h.len < frame || !core_str_starts_with(h, k_b64_open)) {
        return false;
    }
    return memcmp(h.ptr + h.len - k_b64_close.len, k_b64_close.ptr, k_b64_close.len) == 0;
}

static int b64_digit(char ch) {
    if (ch >= 'A' && ch <= 'Z') {
        return ch - 'A';
    }
    if (ch >= 'a' && ch <= 'z') {
        return ch - 'a' + 26;
    }
    if (ch >= '0' && ch <= '9') {
        return ch - '0' + 52;
    }
    if (ch == '+') {
        return 62;
    }
    return ch == '/' ? 63 : B64_NOT_A_DIGIT;
}

static size_t b64_padding(const char *q) {
    if (q[3] != '=') {
        return 0;
    }
    return q[2] == '=' ? 2u : 1u;
}

static bool b64_quantum(const char *q, bool last, unsigned char out[B64_BYTES], size_t *n) {
    size_t pad = b64_padding(q);
    uint32_t bits = 0;
    if (pad > 0 && !last) {
        return false;
    }
    for (size_t k = 0; k < B64_QUANTUM; k++) {
        int d = k < B64_QUANTUM - pad ? b64_digit(q[k]) : 0;
        if (d == B64_NOT_A_DIGIT) {
            return false;
        }
        bits = (bits << 6) | (uint32_t)d;
    }
    if (pad > 0 && (bits & ((1u << (8u * pad)) - 1u)) != 0) {
        return false;
    }
    out[0] = (unsigned char)(bits >> 16);
    out[1] = (unsigned char)(bits >> 8);
    out[2] = (unsigned char)bits;
    *n = B64_BYTES - pad;
    return true;
}

static bool base64_decodes_to(core_str_t enc, core_str_t want) {
    size_t at = 0;
    if (enc.len % B64_QUANTUM != 0) {
        return false;
    }
    for (size_t q = 0; q < enc.len; q += B64_QUANTUM) {
        unsigned char out[B64_BYTES];
        size_t n = 0;
        if (!b64_quantum(enc.ptr + q, q + B64_QUANTUM == enc.len, out, &n)) {
            return false;
        }
        if (want.len - at < n || memcmp(out, want.ptr + at, n) != 0) {
            return false;
        }
        at += n;
    }
    return at == want.len;
}

bool mcpi_header_names(core_str_t header, core_str_t name) {
    core_str_t inner;
    if (!is_base64_wrapped(header)) {
        return core_str_eq(header, name);
    }
    inner.ptr = header.ptr + k_b64_open.len;
    inner.len = header.len - k_b64_open.len - k_b64_close.len;
    return base64_decodes_to(inner, name);
}
