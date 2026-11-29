#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "systems/club/reservations/resvtool/tests/rvtfx.h"

enum { MODE_RAW = 0, HEADER_BYTES = 3, KEYED_BYTES = 8192, GROWTH_LIMIT = 48, KEYS = 14, BASES = 4, TOOLS = 6 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static const char *const k_tools[TOOLS] = {"list_reservations",  "get_reservation",       "update_reservation",
                                           "cancel_reservation", "reinstate_reservation", "book_reservation"};
static const char *const k_keys[KEYS] = {"event_id", "date",  "include_cancelled", "offset", "reservation_id",
                                         "table",    "party_size", "arrival", "notes",  "reason",
                                         "guest_name", "phone", "email",   "language"};
static const char *const k_bases[BASES] = {
    "{",
    "{\"reservation_id\":\"2b7e1516-28ae-4d2a-9f15-88094f3c4a01\",",
    "{\"event_id\":\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f\",",
    "{\"event_id\":\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f\",\"table\":\"z-1\",\"party_size\":3,\"arrival\":\"23:00\",\"guest_name\":\"F\","};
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
    rvtfx_row_t ana = rvtfx_ana(), ben = rvtfx_ben();
    require(rvtfx_standard() && rvtfx_put(&ana) && rvtfx_put(&ben));
    rvtfx_args_begin();
    rvtfx_args_str("reservation_id", rvtfx_resv_text(2));
    rvtfx_args_str("notes", "Видях го пак.");
    require(rvtfx_call("update_reservation", rvtfx_args_end()) && !rvtfx_is_error());
    require(rvtfx_fail(1, "website: table taken"));
    g_ready = true;
}

static bool grown(void) {
    return rvtfx_last_change() > GROWTH_LIMIT || rvtfx_core()->n_records > GROWTH_LIMIT;
}

static size_t keyed_args(const uint8_t *data, size_t size) {
    core_buf_t out;
    core_buf_init(&out, g_keyed, sizeof g_keyed);
    core_buf_put_str(&out, core_str_from_cstr(k_bases[data[2] % BASES]));
    core_buf_put_char(&out, '"');
    core_buf_put_str(&out, core_str_from_cstr(k_keys[data[2] / BASES % KEYS]));
    core_buf_put_str(&out, core_str_from_cstr("\":"));
    core_buf_put(&out, data + HEADER_BYTES, size - HEADER_BYTES);
    core_buf_put_char(&out, '}');
    return core_buf_overflow(&out) ? 0 : core_buf_len(&out);
}

static void call_every_tool(const char *json, size_t len) {
    size_t tool;
    for (tool = 0; tool < TOOLS; tool++) {
        require(rvtfx_call_bytes(k_tools[tool], json, len));
        require(rvtfx_text_len() > 0 && rvtfx_text_len() <= RVTFX_TEXT_BUDGET);
        require(rvtfx_text()[rvtfx_text_len() - 1] == '\n');
        require(valid_utf8(rvtfx_text(), rvtfx_text_len()));
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t len;
    if (size < HEADER_BYTES) return 0;
    if (!g_ready || grown()) seed_store();
    rvtfx_as(data[0] % 4, RVTFX_NOW + (int64_t)(data[0] / 4) * RVTFX_DAY);
    if (data[1] % 2 == MODE_RAW) {
        call_every_tool((const char *)data + HEADER_BYTES, size - HEADER_BYTES);
        return 0;
    }
    len = keyed_args(data, size);
    if (len > 0) call_every_tool(g_keyed, len);
    return 0;
}
