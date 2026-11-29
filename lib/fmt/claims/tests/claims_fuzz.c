#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/fmt/claims/claims.h"
#include "lib/fmt/jutf8/jutf8.h"

enum { MAX_TOKEN = 9000, OUT_ROOM = 256, CANARY_BYTES = 32, CANARY = 0xC3, N_PICKS = 4, CAP_STEPS = 64 };

typedef struct {
    claims_segment_t segment;
    const char *name;
} pick_t;

static const pick_t k_picks[N_PICKS] = {
    {CLAIMS_PAYLOAD, "email"}, {CLAIMS_HEADER, "kid"}, {CLAIMS_HEADER, "alg"}, {CLAIMS_PAYLOAD, "sub"}};

static uint8_t g_scratch[CLAIMS_SCRATCH_BYTES + CANARY_BYTES];
static char g_out[OUT_ROOM + CANARY_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool ok) {
    if (!ok) {
        abort();
    }
}

static bool canaries_intact(const uint8_t *tail) {
    for (size_t at = 0; at < CANARY_BYTES; at++) {
        if (tail[at] != CANARY) {
            return false;
        }
    }
    return true;
}

static bool valid_utf8(const char *text, size_t len) {
    size_t at = 0;
    while (at < len) {
        size_t step = json_utf8_seq_len((const unsigned char *)text + at, len - at);
        if (step == 0) {
            return false;
        }
        at += step;
    }
    return true;
}

static bool inside(core_str_t view, core_str_t token) {
    return view.ptr >= token.ptr && view.len <= token.len && (size_t)(view.ptr - token.ptr) <= token.len - view.len;
}

static void require_split_views(core_str_t token) {
    claims_parts_t parts;
    if (claims_split(token, &parts) != CLAIMS_OK) {
        return;
    }
    require(inside(parts.header, token) && inside(parts.payload, token) && inside(parts.signature, token));
    require(inside(parts.signed_part, token) && parts.signed_part.ptr == token.ptr);
    require(parts.signed_part.len == parts.header.len + 1 + parts.payload.len);
    require(token.ptr[parts.signed_part.len] == '.');
    require(memchr(token.ptr, '.', parts.signed_part.len) == parts.payload.ptr - 1);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t token;
    size_t cap;
    size_t len = SIZE_MAX;
    claims_rc_t rc;
    if (size < 1) {
        return 0;
    }
    token = (core_str_t){(const char *)data + 1, size - 1 > MAX_TOKEN ? MAX_TOKEN : size - 1};
    cap = 1 + (size_t)(data[0] / N_PICKS) % CAP_STEPS * (OUT_ROOM / CAP_STEPS);
    memset(g_scratch, CANARY, sizeof g_scratch);
    memset(g_out, CANARY, sizeof g_out);
    rc = claims_string(token, k_picks[data[0] % N_PICKS].segment, core_str_from_cstr(k_picks[data[0] % N_PICKS].name),
                       g_scratch, CLAIMS_SCRATCH_BYTES, g_out, cap, &len);
    require(rc >= CLAIMS_OK && rc <= CLAIMS_E_TOO_SMALL);
    require(rc == CLAIMS_OK || len == 0);
    require(rc != CLAIMS_OK || (len < cap && g_out[len] == 0 && valid_utf8(g_out, len)));
    require(canaries_intact(g_scratch + CLAIMS_SCRATCH_BYTES));
    require(canaries_intact((const uint8_t *)g_out + cap));
    require_split_views(token);
    return 0;
}
