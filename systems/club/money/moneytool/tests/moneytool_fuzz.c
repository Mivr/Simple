#include <stdlib.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/club/money/moneytool/tests/mtfx.h"

enum { HEADER_BYTES = 2, MAX_INPUT = 4096, ARENA_BYTES = 262144, TEXT_CAP = 32768, BUDGET = 24000, N_TIMES = 4 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static bool g_ready;
static moneytool_ctx_t g_ctx;
static _Alignas(64) unsigned char g_arena_memory[ARENA_BYTES];
static char g_text[TEXT_CAP];
static char g_wrapped[MAX_INPUT + 128];

static const char *const k_keys[] = {"date", "event_id", "from_date", "to_date", "expected", "offset", "low"};
static const char k_number_bytes[] = "0123456789.-e";

static void require(bool ok) {
    if (!ok) abort();
}

static const mtfx_receipt_t door = {SALES_REG_DOOR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 1500, 0, 0, 0};
static const mtfx_receipt_t bar = {SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 0, 2200, 0, 150};
static const mtfx_receipt_t refund = {SALES_REG_OTHER, SALES_STATUS_COMPLETE, SALES_KIND_REFUND, 300, 0, 0, 0};
static const mtfx_receipt_t open_one = {SALES_REG_BAR, SALES_STATUS_OPEN, SALES_KIND_SALE, 0, 900, 0, 0};

static void prepare(void) {
    club_env_t env;
    require(mtfx_open(mtfx_local("2026-12-08", 12, 0)));
    require(mtfx_example_week());
    require(mtfx_receipts(9000, 3, "2026-12-01", &door) && mtfx_receipts(9100, 2, "2026-12-01", &bar));
    require(mtfx_receipts(9200, 1, "2026-12-02", &refund) && mtfx_receipts(9300, 1, "2026-12-02", &open_one));
    require(mtfx_totals(mtfx_night("2025-03-14"), 70000, 28000));
    require(mtfx_event("0f0e0d0c-0b0a-4908-8706-050403020100", "2026-12-02", 20, 30, "", 3));
    require(mtfx_taken(mtfx_night_end("2026-12-05")));
    env = mtfx_env();
    require(moneytool_toolset.bind(&g_ctx, &env));
    g_ready = true;
}

static bool valid_utf8(core_str_t text) {
    size_t at = 0;
    while (at < text.len) {
        size_t n = json_utf8_seq_len((const unsigned char *)text.ptr + at, text.len - at);
        if (n == 0) return false;
        at += n;
    }
    return true;
}

static void check_text(const core_buf_t *text) {
    core_str_t written = core_buf_str(text);
    require(written.len > 0 && written.len <= BUDGET);
    require(written.ptr[written.len - 1u] == '\n');
    require(valid_utf8(written));
}

static void call_tool(const mcp_tool_t *tool, const json_value_t *args) {
    core_buf_t text;
    bool is_error = false;
    require(core_buf_init(&text, g_text, sizeof g_text));
    require(tool->call(&g_ctx, args, &text, &is_error));
    check_text(&text);
}

static const int64_t *now_choice(uint8_t pick) {
    static int64_t times[N_TIMES];
    times[0] = mtfx_local("2026-12-08", 12, 0);
    times[1] = mtfx_local("2026-12-05", 23, 30);
    times[2] = 0;
    times[3] = mtfx_local("2099-12-31", 23, 59);
    return &times[pick % N_TIMES];
}

static char text_byte(uint8_t byte) {
    return byte < 0x20u || byte >= 0x7Fu || byte == '"' || byte == '\\' ? '0' : (char)byte;
}

static char number_byte(uint8_t byte) {
    return k_number_bytes[byte % (sizeof k_number_bytes - 1u)];
}

static void put_mapped(core_buf_t *out, const uint8_t *data, size_t size, bool number) {
    size_t at;
    for (at = 0; at < size; at++) core_buf_put_char(out, number ? number_byte(data[at]) : text_byte(data[at]));
}

static core_str_t wrapped(uint8_t pick, const uint8_t *data, size_t size) {
    core_buf_t out;
    require(core_buf_init(&out, g_wrapped, sizeof g_wrapped));
    if (pick % 2u == 0) {
        core_buf_put_str(&out, core_str_from_cstr("{\""));
        core_buf_put_str(&out, core_str_from_cstr(k_keys[(pick / 2u) % (sizeof k_keys / sizeof k_keys[0])]));
        core_buf_put_str(&out, core_str_from_cstr("\":\""));
        put_mapped(&out, data, size, false);
        core_buf_put_str(&out, core_str_from_cstr("\"}"));
    } else {
        core_buf_put_str(&out, core_str_from_cstr("{\"date\":\"2026-12-12\",\"expected\":"));
        put_mapped(&out, data, size, true);
        core_buf_put_str(&out, core_str_from_cstr("}"));
    }
    return core_buf_str(&out);
}

static const json_value_t *arguments(core_arena_t *arena, uint8_t pick, const uint8_t *data, size_t size) {
    const json_value_t *args = NULL;
    if (json_parse(arena, (core_str_t){(const char *)data, size}, NULL, &args, NULL) == JSON_OK) return args;
    if (json_parse(arena, wrapped(pick, data, size), NULL, &args, NULL) == JSON_OK) return args;
    return NULL;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_arena_t arena;
    if (!g_ready) prepare();
    if (size < HEADER_BYTES || size > MAX_INPUT) return 0;
    mtfx_set_now(*now_choice(data[1]));
    require(core_arena_init(&arena, g_arena_memory, sizeof g_arena_memory));
    call_tool(&moneytool_toolset.tools[data[0] % moneytool_toolset.n_tools],
              arguments(&arena, (uint8_t)(data[1] / N_TIMES), data + HEADER_BYTES, size - HEADER_BYTES));
    return 0;
}
