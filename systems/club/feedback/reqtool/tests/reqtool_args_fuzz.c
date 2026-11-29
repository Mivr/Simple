#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "systems/club/feedback/reqtool/tests/rtfx.h"

enum { MODE_RAW = 0, HEADER_BYTES = 3, KEYED_BYTES = 8192, GROWTH_LIMIT = 48, KEYS = 11 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static const char *const k_keys[KEYS] = {"title", "body", "status", "kind", "mine", "offset",
                                         "comments_from", "text", "duplicate_of", "note", "id"};
static bool g_ready;
static char g_keyed[KEYED_BYTES];

static void require(bool ok) {
    if (!ok) abort();
}

static size_t sequence_length(const unsigned char *text, size_t left) {
    unsigned char lead = text[0];
    size_t need = lead < 0x80 ? 1 : lead >= 0xC2 && lead <= 0xDF ? 2 : lead >= 0xE0 && lead <= 0xEF ? 3
                                : lead >= 0xF0 && lead <= 0xF4 ? 4 : 0;
    size_t at;
    if (need == 0 || need > left) return 0;
    for (at = 1; at < need; at++) {
        if ((text[at] & 0xC0) != 0x80) return 0;
    }
    if (lead == 0xE0 && text[1] < 0xA0) return 0;
    if (lead == 0xED && text[1] > 0x9F) return 0;
    if (lead == 0xF0 && text[1] < 0x90) return 0;
    if (lead == 0xF4 && text[1] > 0x8F) return 0;
    return need;
}

static bool valid_utf8(const char *text, size_t len) {
    size_t at = 0;
    while (at < len) {
        size_t step = sequence_length((const unsigned char *)text + at, len - at);
        if (step == 0) return false;
        at += step;
    }
    return true;
}

static void seed_store(void) {
    require(rtfx_open() && rtfx_people());
    require(rtfx_new_request(REQTOOL_REQUEST_FEATURE, RTFX_MIRA, RTFX_NOW - RTFX_DAY, "Export sales by weekday",
                             "Per weekday.\nFor three months.") == 1);
    require(rtfx_new_request(REQTOOL_REPORT_BUG, RTFX_TEO, RTFX_NOW - RTFX_HOUR, "Lights stay on", NULL) == 2);
    require(rtfx_comment(RTFX_DARA, RTFX_NOW, 1, "Per night?"));
    require(rtfx_move(RTFX_TEO, RTFX_NOW, 2, "confirmed", "seen twice"));
    rtfx_fail_submit(2);
    rtfx_new_request(REQTOOL_REQUEST_FEATURE, RTFX_DARA, RTFX_NOW, "Never fully sent", NULL);
    rtfx_fail_submit(0);
    g_ready = true;
}

static bool grown(void) {
    const reqtool_ctx_t *ctx = rtfx_ctx();
    return ctx->requests->n_requests > GROWTH_LIMIT || ctx->comments->n_comments > GROWTH_LIMIT ||
           ctx->history->n_changes > GROWTH_LIMIT;
}

static size_t keyed_args(const uint8_t *data, size_t size) {
    core_buf_t out;
    core_buf_init(&out, g_keyed, sizeof g_keyed);
    core_buf_put_str(&out, core_str_from_cstr("{\"id\":\"R-"));
    core_buf_put_u64(&out, (uint64_t)(data[2] % 4));
    core_buf_put_str(&out, core_str_from_cstr("\",\""));
    core_buf_put_str(&out, core_str_from_cstr(k_keys[data[2] / 4 % KEYS]));
    core_buf_put_str(&out, core_str_from_cstr("\":"));
    core_buf_put(&out, data + HEADER_BYTES, size - HEADER_BYTES);
    core_buf_put_char(&out, '}');
    return core_buf_overflow(&out) ? 0 : core_buf_len(&out);
}

static void call_every_tool(const char *json, size_t len) {
    size_t tool;
    for (tool = 0; tool < REQTOOL_N_TOOLS; tool++) {
        require(rtfx_call_bytes(tool, json, len));
        require(rtfx_text_len() > 0 && rtfx_text_len() <= RTFX_TEXT_BUDGET);
        require(rtfx_text()[rtfx_text_len() - 1] == '\n');
        require(valid_utf8(rtfx_text(), rtfx_text_len()));
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t len;
    if (size < HEADER_BYTES) return 0;
    if (!g_ready || grown()) seed_store();
    rtfx_as(data[0] % 4, RTFX_NOW + (int64_t)(data[0] / 4) * RTFX_HOUR);
    if (data[1] % 2 == MODE_RAW) {
        call_every_tool((const char *)data + HEADER_BYTES, size - HEADER_BYTES);
        return 0;
    }
    len = keyed_args(data, size);
    if (len > 0) call_every_tool(g_keyed, len);
    return 0;
}
