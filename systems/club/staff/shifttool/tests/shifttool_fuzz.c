#include <stdlib.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/club/staff/shifttool/tests/stfx.h"

enum { HEADER_BYTES = 2, MAX_INPUT = 4096, ARENA_BYTES = 262144, N_TIMES = 4, N_CALLERS = 4, BUILT_CAP = 8192 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static bool g_ready;
static _Alignas(64) unsigned char g_arena_memory[ARENA_BYTES];
static char g_text[STFX_TEXT_CAP];
static char g_built[BUILT_CAP];

static const char *const k_keys[] = {"event_id",   "date",     "from_date", "to_date", "person", "offset",
                                     "position",   "slot",     "start_time", "end_time", "pay_cents", "note",
                                     "series_id",  "shifts",   "id",         "name",     "bogus"};

static const char *const k_values[] = {
    "\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\"",
    "\"3c2b1a09-8f7e-4d6c-9b5a-4e3d2c1b0a99\"",
    "\"0d9e7a52-1c3b-4f6d-8e2a-5b4c3d2e1f00\"",
    "\"7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10\"",
    "\"9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d\"",
    "\"1c2d3e4f-5a6b-4c7d-8e9f-0a1b2c3d4e5f\"",
    "\"2026-12-04\"",
    "\"2026-12-01\"",
    "\"2026-12-31\"",
    "\"2026-12-06\"",
    "\"barman\"",
    "\"DJ\"",
    "\"door\"",
    "\"sam@example.com\"",
    "\"robin@example.com\"",
    "\"21:30\"",
    "\"04:00\"",
    "\"11:59\"",
    "\"\"",
    "\"a short note\"",
    "\"wardrobe\"",
    "0",
    "1",
    "2",
    "5",
    "32",
    "255",
    "-1",
    "1000000",
    "1.5",
    "null",
    "true",
    "{}",
    "[]",
    "[{\"position\":\"door\",\"count\":2,\"start_offset_min\":-30}]",
    "[{\"position\":\"barman\"},{\"position\":\"host\",\"count\":12}]",
};

static void require(bool ok) {
    if (!ok) abort();
}

static void prepare(void) {
    bool is_error = true;
    require(stfx_scene());
    stfx_call("assign_shift", "{\"event_id\":\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\",\"position\":\"barman\",\"person\":1}",
              &is_error);
    require(!is_error);
    stfx_call("add_shift", "{\"event_id\":\"3c2b1a09-8f7e-4d6c-9b5a-4e3d2c1b0a99\",\"position\":\"door\",\"person\":2,"
                           "\"note\":\"invented\"}",
              &is_error);
    require(!is_error);
    stfx_call("assign_shift", "{\"event_id\":\"7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10\",\"position\":\"host\",\"person\":3}",
              &is_error);
    require(!is_error && stfx_drop_event(STFX_FRI2));
    require(stfx_tick(stfx_local("2026-12-04", 22, 30)) == 1);
    require(stfx_save() && stfx_restore());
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
    require(written.len > 0 && written.len <= STFX_TEXT_BUDGET);
    require(written.ptr[written.len - 1u] == '\n');
    require(valid_utf8(written));
}

static void call_tool(const mcp_tool_t *tool, const json_value_t *args) {
    core_buf_t text;
    bool is_error = false;
    size_t before = stfx_log_len();
    require(core_buf_init(&text, g_text, sizeof g_text));
    require(tool->call(stfx_ctx(), args, &text, &is_error));
    check_text(&text);
    require(tool->flags != MCP_TOOL_READ_ONLY || stfx_log_len() == before);
    if (stfx_log_len() != 0) require(stfx_restore());
}

static void put_pair(core_buf_t *out, uint8_t key, uint8_t value, bool first) {
    core_buf_put_str(out, core_str_from_cstr(first ? "\"" : ",\""));
    core_buf_put_str(out, core_str_from_cstr(k_keys[key % (sizeof k_keys / sizeof k_keys[0])]));
    core_buf_put_str(out, core_str_from_cstr("\":"));
    core_buf_put_str(out, core_str_from_cstr(k_values[value % (sizeof k_values / sizeof k_values[0])]));
}

static core_str_t built(const uint8_t *data, size_t size) {
    core_buf_t out;
    uint32_t used = 0;
    size_t at;
    require(core_buf_init(&out, g_built, sizeof g_built));
    core_buf_put_char(&out, '{');
    for (at = 0; at + 1u < size; at += 2u) {
        uint32_t bit = 1u << (data[at] % (sizeof k_keys / sizeof k_keys[0]));
        if ((used & bit) != 0) continue;
        put_pair(&out, data[at], data[at + 1u], used == 0);
        used |= bit;
    }
    core_buf_put_char(&out, '}');
    return core_buf_str(&out);
}

static const json_value_t *arguments(core_arena_t *arena, uint8_t pick, const uint8_t *data, size_t size) {
    const json_value_t *args = NULL;
    core_str_t raw = {(const char *)data, size};
    if (pick % 2u == 0 && size == 0) return NULL;
    if (pick % 2u == 0 && json_parse(arena, raw, NULL, &args, NULL) == JSON_OK) return args;
    if (json_parse(arena, built(data, size), NULL, &args, NULL) == JSON_OK) return args;
    return NULL;
}

static void set_clock(uint8_t pick) {
    static const uint32_t callers[N_CALLERS] = {0, STFX_ALEX, STFX_SAM, 99};
    int64_t times[N_TIMES];
    times[0] = stfx_local("2026-12-01", 12, 0);
    times[1] = stfx_local("2026-12-04", 23, 0);
    times[2] = stfx_local("2027-06-01", 9, 0);
    times[3] = 0;
    stfx_set_now(times[pick % N_TIMES]);
    stfx_set_caller(callers[(pick / N_TIMES) % N_CALLERS]);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_arena_t arena;
    if (!g_ready) prepare();
    if (size < HEADER_BYTES || size > MAX_INPUT) return 0;
    set_clock(data[1]);
    require(core_arena_init(&arena, g_arena_memory, sizeof g_arena_memory));
    call_tool(&shifttool_toolset.tools[data[0] % shifttool_toolset.n_tools],
              arguments(&arena, (uint8_t)(data[1] / (N_TIMES * N_CALLERS)), data + HEADER_BYTES, size - HEADER_BYTES));
    return 0;
}
