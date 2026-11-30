#include <stdlib.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/club/notify/alerttool/tests/atfx.h"

enum {
    HEADER_BYTES = 2,
    MAX_INPUT = 4096,
    ARENA_BYTES = 262144,
    TEXT_CAP = 32768,
    BUDGET = 24000,
    SEEDED = 40,
    N_TIMES = 4,
    N_SHAPES = 3,
    N_CALLERS = 6
};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static bool g_ready;
static _Alignas(64) unsigned char g_arena_memory[ARENA_BYTES];
static char g_text[TEXT_CAP];
static char g_wrapped[MAX_INPUT * 2 + 512];

static const char *const k_keys[] = {"status", "from_date", "to_date", "offset", "notification_id", "note", "action"};
static const char *const k_number_templates[] = {
    "{\"notification_id\":",
    "{\"status\":\"all\",\"offset\":",
    "{\"status\":\"done\",\"from_date\":\"2026-11-01\",\"offset\":",
};
static const char *const k_note_templates[] = {
    "{\"notification_id\":3,\"note\":\"",
    "{\"notification_id\":17,\"note\":\"",
    "{\"status\":\"all\",\"to_date\":\"",
};
static const uint16_t k_kinds[] = {NOTIFY_KIND_PAYMENT_OVERDUE, NOTIFY_KIND_CARD_GAP, NOTIFY_KIND_ADAPTER_FAILING,
                                   NOTIFY_KIND_INVOICE_UNPAID};
static const char k_number_bytes[] = "0123456789.-e+";

static void require(bool ok) {
    if (!ok) abort();
}

static void seed_one(uint32_t number) {
    atfx_raise_t raise = atfx_numbered(k_kinds[number % 4u], number, atfx_local("2026-11-01", 8, 0) + number * 86400,
                                       "Ціна та сума не збігаються");
    raise.amount_cents = (int64_t)number * 1234 - 20000;
    raise.night = (int32_t)(number % 3u == 0 ? 0 : atfx_day("2026-11-01") + (int32_t)number);
    raise.subject[4] = (uint8_t)(number % 5u == 0 ? 7 : 0);
    raise.subject[9] = (uint8_t)(number % 7u == 0 ? 1 : 0);
    require(atfx_raise(&raise) == number);
}

static void prepare(void) {
    uint32_t number;
    require(atfx_open(atfx_local("2026-12-06", 12, 0)));
    for (number = 1; number <= SEEDED; number++) seed_one(number);
    require(atfx_close(2, ATFX_VERA, atfx_local("2026-12-01", 9, 0), "оплачено готівкою | без чека"));
    require(atfx_close(4, ATFX_UNKNOWN, atfx_local("2026-12-01", 9, 0), NULL));
    require(atfx_close_reserving(6, 100));
    g_ready = true;
}

static bool valid_utf8(core_str_t text) {
    size_t at = 0;
    while (at < text.len) {
        size_t length = json_utf8_seq_len((const unsigned char *)text.ptr + at, text.len - at);
        if (length == 0) return false;
        at += length;
    }
    return true;
}

static void check_text(const core_buf_t *text) {
    core_str_t written = core_buf_str(text);
    require(written.len > 0 && written.len <= BUDGET);
    require(written.ptr[written.len - 1u] == '\n');
    require(memchr(written.ptr, 0, written.len) == NULL);
    require(valid_utf8(written));
}

static void call_tool(const mcp_tool_t *tool, const json_value_t *args) {
    core_buf_t text;
    bool is_error = false;
    require(core_buf_init(&text, g_text, sizeof g_text));
    require(tool->call(atfx_ctx(), args, &text, &is_error));
    check_text(&text);
}

static int64_t now_choice(uint8_t pick) {
    if (pick % N_TIMES == 0) return atfx_local("2026-12-06", 12, 0);
    if (pick % N_TIMES == 1) return atfx_local("2026-07-07", 3, 30);
    if (pick % N_TIMES == 2) return 0;
    return atfx_local("2099-12-31", 23, 59);
}

static char text_byte(uint8_t byte) {
    return byte < 0x20u || byte == 0x7Fu || byte == '"' || byte == '\\' ? 'x' : (char)byte;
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

static void put_number_template(core_buf_t *out, uint8_t pick, const uint8_t *data, size_t size) {
    size_t count = sizeof k_number_templates / sizeof k_number_templates[0];
    core_buf_put_str(out, core_str_from_cstr(k_number_templates[pick % count]));
    put_mapped(out, data, size, true);
    core_buf_put_str(out, core_str_from_cstr("}"));
}

static void put_note_template(core_buf_t *out, uint8_t pick, const uint8_t *data, size_t size) {
    size_t count = sizeof k_note_templates / sizeof k_note_templates[0];
    core_buf_put_str(out, core_str_from_cstr(k_note_templates[pick % count]));
    put_mapped(out, data, size, false);
    core_buf_put_str(out, core_str_from_cstr("\"}"));
}

static core_str_t wrapped(uint8_t pick, const uint8_t *data, size_t size) {
    core_buf_t out;
    require(core_buf_init(&out, g_wrapped, sizeof g_wrapped));
    if (pick % N_SHAPES == 0) {
        put_keyed(&out, (uint8_t)(pick / N_SHAPES), data, size);
    } else if (pick % N_SHAPES == 1) {
        put_number_template(&out, (uint8_t)(pick / N_SHAPES), data, size);
    } else {
        put_note_template(&out, (uint8_t)(pick / N_SHAPES), data, size);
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
    if (!g_ready || notify_open_count(atfx_ctx()->alerts) == 0) prepare();
    if (size < HEADER_BYTES || size > MAX_INPUT) return 0;
    atfx_set_now(now_choice(data[1]));
    atfx_set_caller((uint32_t)(data[1] % N_CALLERS));
    require(core_arena_init(&arena, g_arena_memory, sizeof g_arena_memory));
    call_tool(&alerttool_toolset.tools[data[0] % alerttool_toolset.n_tools],
              arguments(&arena, (uint8_t)(data[1] / N_TIMES), data + HEADER_BYTES, size - HEADER_BYTES));
    return 0;
}
