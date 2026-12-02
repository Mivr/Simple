/* lib/fmt/pct/src/pct.c: percent-encoding (split from //lib/fmt/url). */
#include "lib/fmt/pct/pct.h"

#include "lib/base/core/parse.h"

static bool bad_ptr(core_str_t s) {
    return s.ptr == NULL && s.len > 0;
}

static url_status_t finish(const core_buf_t *out) {
    return core_buf_overflow(out) ? URL_E_OVERFLOW : URL_OK;
}

static bool is_unreserved(char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' ||
           c == '.' || c == '_' || c == '~';
}

static void wipe_triple(volatile char *triple) {
    for (size_t i = 0; i < 3; i++) {
        triple[i] = 0;
    }
}

static void put_pct(core_buf_t *out, core_str_t in) {
    static const char hex[] = "0123456789ABCDEF";
    for (size_t i = 0; i < in.len; i++) {
        char c = in.ptr[i];
        if (is_unreserved(c)) {
            core_buf_put_char(out, c);
        } else {
            unsigned char u = (unsigned char)c;
            char t[3] = {'%', hex[u >> 4U], hex[u & 15U]};
            core_buf_put(out, t, 3);
            wipe_triple(t);
        }
    }
}

url_status_t url_pct_encode(core_buf_t *out, core_str_t in) {
    if (out == NULL || bad_ptr(in)) {
        return URL_E_ARG;
    }
    put_pct(out, in);
    return finish(out);
}

static bool decode_ok(core_str_t in) {
    for (size_t i = 0; i < in.len; i++) {
        if (in.ptr[i] == '%') {
            if (in.len - i < 3U || core_parse_hex_nibble(in.ptr[i + 1U]) < 0 ||
                core_parse_hex_nibble(in.ptr[i + 2U]) < 0) {
                return false;
            }
            i += 2U;
        }
    }
    return true;
}

url_status_t url_pct_decode(core_buf_t *out, core_str_t in) {
    if (out == NULL || bad_ptr(in)) {
        return URL_E_ARG;
    }
    if (!decode_ok(in)) {
        return URL_E_INVALID;
    }
    for (size_t i = 0; i < in.len; i++) {
        if (in.ptr[i] == '%') {
            int hi = core_parse_hex_nibble(in.ptr[i + 1U]);
            int lo = core_parse_hex_nibble(in.ptr[i + 2U]);
            core_buf_put_char(out, (char)(unsigned char)((hi << 4) | lo));
            i += 2U;
        } else {
            core_buf_put_char(out, in.ptr[i]);
        }
    }
    return finish(out);
}
