#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/club/root/synctool/tests/stfx.h"

enum { MAX_INPUT = 4096, ARENA_CAP = 1 << 20, TEXT_BUDGET = 24000, PICK_BYTES = 1 };

static _Alignas(16) unsigned char g_arena_memory[ARENA_CAP];
static char g_text[STFX_TEXT_CAP];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool ok) {
    if (!ok) abort();
}

static bool valid_utf8(core_str_t s) {
    size_t i = 0;
    while (i < s.len) {
        size_t n = json_utf8_seq_len((const unsigned char *)s.ptr + i, s.len - i);
        if (n == 0) return false;
        i += n;
    }
    return true;
}

static void open_some(uint8_t pick) {
    const club_adapter_t *all[] = {&stfx_till, &stfx_doors, &stfx_shop, &stfx_lost};
    size_t n = (size_t)(pick >> 1) % (SYNCTOOL_ADAPTERS_MAX + 1u);
    require(stfx_open(all, n));
}

static void check_answer(const core_buf_t *text, bool is_error, size_t submits_before) {
    core_str_t s = core_buf_str(text);
    require(s.len > 0 && s.len <= TEXT_BUDGET);
    require(valid_utf8(s));
    if (is_error) require(stfx_submits() == submits_before);
    if (is_error) require(s.ptr[s.len - 1] == '.');
    if (!is_error) require(s.ptr[s.len - 1] == '\n');
}

static void call_tool(size_t tool, const json_value_t *args) {
    core_buf_t text;
    bool is_error = false;
    size_t before = stfx_submits();
    bool answered;
    require(core_buf_init(&text, g_text, sizeof g_text));
    answered = synctool_toolset.tools[tool].call(stfx_ctx(), args, &text, &is_error);
    require(answered == (args == NULL || json_type(args) == JSON_OBJECT));
    if (answered) check_answer(&text, is_error, before);
    if (tool == STFX_TOOL_STATUS) require(stfx_submits() == before);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_arena_t arena;
    const json_value_t *args = NULL;
    core_str_t body;
    if (size < PICK_BYTES || size > MAX_INPUT) return 0;
    open_some(data[0]);
    body.ptr = (const char *)data + PICK_BYTES;
    body.len = size - PICK_BYTES;
    require(core_arena_init(&arena, g_arena_memory, sizeof g_arena_memory));
    if (json_parse(&arena, body, NULL, &args, NULL) != JSON_OK) args = NULL;
    call_tool((data[0] & 1u) ? STFX_TOOL_NOW : STFX_TOOL_STATUS, args);
    return 0;
}
