#include <string.h>

#include "lib/base/core/buf.h"
#include "systems/club/root/app/tests/appfx.h"

enum { JWT_CAP = 4096, GROUP_IN = 3, SEXTET_MASK = 0x3F };

static const char k_alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
static const char k_header[] = "{\"alg\":\"RS256\",\"typ\":\"JWT\",\"kid\":\"invented-key-1\"}";
static const char k_signature[] = "an invented signature that nothing checks yet";

static char g_jwt[JWT_CAP];

static void put_sextet(core_buf_t *b, uint32_t bits, unsigned shift) {
    core_buf_put_char(b, k_alphabet[(bits >> shift) & SEXTET_MASK]);
}

static void put_group(core_buf_t *b, const unsigned char *p, size_t n) {
    uint32_t bits = (uint32_t)p[0] << 16;
    bits |= n > 1 ? (uint32_t)p[1] << 8 : 0u;
    bits |= n > 2 ? (uint32_t)p[2] : 0u;
    put_sextet(b, bits, 18);
    put_sextet(b, bits, 12);
    if (n > 1) {
        put_sextet(b, bits, 6);
    }
    if (n > 2) {
        put_sextet(b, bits, 0);
    }
}

static void put_base64url(core_buf_t *b, const char *text) {
    const unsigned char *p = (const unsigned char *)text;
    size_t n = strlen(text);
    for (size_t at = 0; at < n; at += GROUP_IN) {
        put_group(b, p + at, n - at < GROUP_IN ? n - at : GROUP_IN);
    }
}

const char *fx_jwt(const char *payload_json) {
    core_buf_t b;
    if (!core_buf_init(&b, g_jwt, sizeof g_jwt)) {
        return "";
    }
    put_base64url(&b, k_header);
    core_buf_put_char(&b, '.');
    put_base64url(&b, payload_json);
    core_buf_put_char(&b, '.');
    put_base64url(&b, k_signature);
    return core_buf_overflow(&b) ? "" : core_buf_cstr(&b);
}
