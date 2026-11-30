#include <stdlib.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/club/money/ledgertool/tests/ltstory.h"

enum {
    HEADER_BYTES = 2,
    MAX_INPUT = 4096,
    ARENA_BYTES = 262144,
    TEXT_CAP = 32768,
    BUDGET = 24000,
    N_TIMES = 4,
    ENTRIES_BEFORE_RESET = 1200,
    COUNTS_BEFORE_RESET = 300,
    VOIDS_BEFORE_RESET = 300
};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static bool g_ready;
static _Alignas(64) unsigned char g_arena_memory[ARENA_BYTES];
static char g_text[TEXT_CAP];
static char g_wrapped[MAX_INPUT * 2 + 512];

static const char *const k_keys[] = {"from_date", "to_date",  "kind",         "category",     "direction",
                                     "offset",    "date",     "amount",       "counterparty", "note",
                                     "till",      "reason",   "entry_id",     "pieces",       "coins",
                                     "total",     "book_difference", "before_count", "replaces_entry_id"};
static const char k_backdated[] = "{\"direction\":\"in\",\"till\":\"bar\",\"counterparty\":\"Fuzz\",\"note\":"
                                  "\"fuzz\",\"date\":\"2026-12-05\",\"before_count\":true,\"amount\":";
static const char *const k_templates[] = {
    "{\"direction\":\"out\",\"counterparty\":\"Fuzz\",\"note\":\"fuzz\",\"amount\":",
    k_backdated,
    "{\"replaces_entry_id\":404,\"amount\":",
    "{\"reason\":\"fuzz\",\"before_count\":true,\"entry_id\":",
    "{\"date\":\"2026-12-06\",\"pieces\":{\"100\":3,\"5\":1},\"total\":",
    "{\"date\":\"2026-12-06\",\"book_difference\":false,\"coins\":",
    "{\"from_date\":\"2026-08-01\",\"to_date\":\"2026-12-06\",\"offset\":",
    "{\"from_date\":\"2026-01-01\",\"offset\":",
};
static const char k_number_bytes[] = "0123456789.-e+";

static void require(bool ok) {
    if (!ok) abort();
}

static void prepare(void) {
    require(ltstory_through(LTSTORY_MORNING));
    g_ready = true;
}

static bool full_enough(void) {
    const ledger_slice_t *ledger = ltfx_ctx()->ledger;
    return ledger == NULL || ledger->n_entries > ENTRIES_BEFORE_RESET || ledger->n_counts > COUNTS_BEFORE_RESET ||
           ledger->n_voids > VOIDS_BEFORE_RESET;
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
    require(tool->call(ltfx_ctx(), args, &text, &is_error));
    check_text(&text);
}

static int64_t now_choice(uint8_t pick) {
    if (pick % N_TIMES == 0) return ltfx_local("2026-12-06", 12, 0);
    if (pick % N_TIMES == 1) return ltfx_local("2026-12-07", 3, 30);
    if (pick % N_TIMES == 2) return 0;
    return ltfx_local("2099-12-31", 23, 59);
}

static char text_byte(uint8_t byte) {
    return byte < 0x20u || byte >= 0x7Fu || byte == '"' || byte == '\\' ? 'x' : (char)byte;
}

static char number_byte(uint8_t byte) {
    return k_number_bytes[byte % (sizeof k_number_bytes - 1u)];
}

static void put_mapped(core_buf_t *out, const uint8_t *data, size_t size, bool number) {
    size_t at;
    for (at = 0; at < size; at++) core_buf_put_char(out, number ? number_byte(data[at]) : text_byte(data[at]));
}

static void put_keyed(core_buf_t *out, uint8_t pick, const uint8_t *data, size_t size) {
    core_buf_put_str(out, core_str_from_cstr("{\""));
    core_buf_put_str(out, core_str_from_cstr(k_keys[pick % (sizeof k_keys / sizeof k_keys[0])]));
    core_buf_put_str(out, core_str_from_cstr("\":\""));
    put_mapped(out, data, size, false);
    core_buf_put_str(out, core_str_from_cstr("\"}"));
}

static void put_templated(core_buf_t *out, uint8_t pick, const uint8_t *data, size_t size) {
    core_buf_put_str(out, core_str_from_cstr(k_templates[pick % (sizeof k_templates / sizeof k_templates[0])]));
    put_mapped(out, data, size, true);
    core_buf_put_str(out, core_str_from_cstr("}"));
}

static core_str_t wrapped(uint8_t pick, const uint8_t *data, size_t size) {
    core_buf_t out;
    require(core_buf_init(&out, g_wrapped, sizeof g_wrapped));
    if (pick % 2u == 0) {
        put_keyed(&out, (uint8_t)(pick / 2u), data, size);
    } else {
        put_templated(&out, (uint8_t)(pick / 2u), data, size);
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
    if (!g_ready || full_enough()) prepare();
    if (size < HEADER_BYTES || size > MAX_INPUT) return 0;
    ltfx_set_now(now_choice(data[1]));
    ltfx_set_caller((uint32_t)(data[1] % 5u));
    require(core_arena_init(&arena, g_arena_memory, sizeof g_arena_memory));
    call_tool(&ledgertool_toolset.tools[data[0] % ledgertool_toolset.n_tools],
              arguments(&arena, (uint8_t)(data[1] / N_TIMES), data + HEADER_BYTES, size - HEADER_BYTES));
    return 0;
}
