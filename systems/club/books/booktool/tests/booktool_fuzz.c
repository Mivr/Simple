#include <stdlib.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/club/books/booktool/tests/btfx.h"

enum {
    HEADER_BYTES = 2,
    MAX_INPUT = 4096,
    ARENA_BYTES = 262144,
    TEXT_CAP = 32768,
    BUDGET = 24000,
    N_TIMES = 3,
    N_SHAPES = 3,
    LINES_BEFORE_RESET = 12000,
    HELD_LINES = 20
};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static bool g_ready;
static _Alignas(64) unsigned char g_arena_memory[ARENA_BYTES];
static char g_text[TEXT_CAP];
static char g_wrapped[MAX_INPUT * 2 + 512];

static const char *const k_keys[] = {"month",   "account",    "label",   "kind",       "currency",     "iban",
                                     "opened_date", "closed_date", "statement_id", "from_date", "to_date", "opening",
                                     "closing", "line_count", "md5",     "file_id",    "entered",      "source_file_id",
                                     "lines",   "action"};
static const char k_closing_template[] =
    "{\"account\":\"pay\",\"from_date\":\"2026-11-01\",\"to_date\":\"2026-11-30\",\"opening\":0,\"line_count\":1,"
    "\"closing\":";
static const char k_amount_template[] =
    "{\"statement_id\":1,\"lines\":[{\"booked_date\":\"2026-11-03\",\"bank_ref\":\"9\",\"seq\":1,\"amount\":";
static const char k_name_template[] =
    "{\"statement_id\":1,\"lines\":[{\"booked_date\":\"2026-11-04\",\"amount\":2,\"seq\":2,\"name\":\"Ann\","
    "\"bank_ref\":\"";
static const char k_reference_template[] =
    "{\"statement_id\":1,\"lines\":[{\"booked_date\":\"2026-11-05\",\"amount\":-2,\"bank_ref\":\"77\",\"seq\":3,"
    "\"reference\":\"";
static const char *const k_number_templates[] = {
    "{\"account\":\"wallet\",\"statement_id\":",
    k_closing_template,
    k_amount_template,
    "{\"statement_id\":2,\"lines\":[{\"booked_date\":\"2026-11-03\",\"bank_ref\":\"9\",\"amount\":1,\"seq\":",
    "{\"account\":\"wallet\",\"statement_id\":1,\"file_id\":",
};
static const char *const k_text_templates[] = {
    "{\"month\":\"",
    "{\"account\":\"wallet\",\"label\":\"",
    "{\"label\":\"x\",\"kind\":\"bank\",\"currency\":\"EUR\",\"opened_date\":\"2026-01-01\",\"iban\":\"",
    k_name_template,
    k_reference_template,
    "{\"account\":\"pay\",\"from_date\":\"2026-11-01\",\"opening\":0,\"closing\":0,\"line_count\":0,\"to_date\":\"",
};
static const char k_number_bytes[] = "0123456789.-e+,";

static void require(bool holds) {
    if (!holds) abort();
}

static void prepare(void) {
    require(btfx_open(btfx_local("2026-12-18", 12, 0)));
    require(btfx_account("wallet", BANKBOOK_ACCOUNT_ACQUIRER_WALLET, BTFX_EUR, "BG18XMPL91550123456789",
                         "2025-06-01") == 1);
    require(btfx_account("pay", BANKBOOK_ACCOUNT_PAYMENT_INSTITUTION, BTFX_BGN, NULL, "2025-03-01") == 2);
    require(btfx_files(3) == 3);
    require(btfx_statement(1, "2026-11-01", "2026-11-30", 0, 4000, HELD_LINES + 2) == 1);
    require(btfx_statement(2, "2026-10-01", "2026-10-31", 100, 100, 0) == 2);
    require(btfx_lines_on(1, btfx_day("2026-11-01"), 30, HELD_LINES, 200, 1) == HELD_LINES);
    require(btfx_close_month("2026-09-01"));
    g_ready = true;
}

static bool valid_utf8(core_str_t text) {
    size_t position = 0;
    while (position < text.len) {
        size_t length = json_utf8_seq_len((const unsigned char *)text.ptr + position, text.len - position);
        if (length == 0) return false;
        position += length;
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
    require(tool->call(btfx_ctx(), args, &text, &is_error));
    check_text(&text);
    if (strncmp(g_text, "Refused: ", strlen("Refused: ")) == 0) require(is_error);
}

static int64_t now_choice(uint8_t pick) {
    if (pick % N_TIMES == 0) return btfx_local("2026-12-18", 12, 0);
    if (pick % N_TIMES == 1) return 0;
    return btfx_local("2099-12-31", 23, 59);
}

static char text_byte(uint8_t byte) {
    return byte < 0x20u || byte == 0x7Fu || byte == '"' || byte == '\\' ? 'x' : (char)byte;
}

static char number_byte(uint8_t byte) {
    return k_number_bytes[byte % (sizeof k_number_bytes - 1u)];
}

static void put_mapped(core_buf_t *out, const uint8_t *data, size_t size, bool number) {
    size_t position;
    for (position = 0; position < size; position++) {
        core_buf_put_char(out, number ? number_byte(data[position]) : text_byte(data[position]));
    }
}

static void put_keyed(core_buf_t *out, uint8_t pick, const uint8_t *data, size_t size) {
    core_buf_put_str(out, core_str_from_cstr("{\""));
    core_buf_put_str(out, core_str_from_cstr(k_keys[pick % (sizeof k_keys / sizeof k_keys[0])]));
    core_buf_put_str(out, core_str_from_cstr("\":\""));
    put_mapped(out, data, size, false);
    core_buf_put_str(out, core_str_from_cstr("\"}"));
}

static void put_number_template(core_buf_t *out, uint8_t pick, const uint8_t *data, size_t size) {
    size_t count = sizeof k_number_templates / sizeof k_number_templates[0], chosen = pick % count;
    core_buf_put_str(out, core_str_from_cstr(k_number_templates[chosen]));
    put_mapped(out, data, size, true);
    core_buf_put_str(out, core_str_from_cstr(chosen == 2 || chosen == 3 ? "}]}" : "}"));
}

static void put_text_template(core_buf_t *out, uint8_t pick, const uint8_t *data, size_t size) {
    size_t count = sizeof k_text_templates / sizeof k_text_templates[0], chosen = pick % count;
    core_buf_put_str(out, core_str_from_cstr(k_text_templates[chosen]));
    put_mapped(out, data, size, false);
    core_buf_put_str(out, core_str_from_cstr(chosen == 3 || chosen == 4 ? "\"}]}" : "\"}"));
}

static core_str_t wrapped(uint8_t pick, const uint8_t *data, size_t size) {
    core_buf_t out;
    require(core_buf_init(&out, g_wrapped, sizeof g_wrapped));
    if (pick % N_SHAPES == 0) {
        put_keyed(&out, (uint8_t)(pick / N_SHAPES), data, size);
    } else if (pick % N_SHAPES == 1) {
        put_number_template(&out, (uint8_t)(pick / N_SHAPES), data, size);
    } else {
        put_text_template(&out, (uint8_t)(pick / N_SHAPES), data, size);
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
    if (!g_ready || btfx_book()->n_lines > LINES_BEFORE_RESET) prepare();
    if (size < HEADER_BYTES || size > MAX_INPUT) return 0;
    btfx_set_now(now_choice(data[1]));
    require(core_arena_init(&arena, g_arena_memory, sizeof g_arena_memory));
    call_tool(&booktool_toolset.tools[data[0] % booktool_toolset.n_tools],
              arguments(&arena, (uint8_t)(data[1] / N_TIMES), data + HEADER_BYTES, size - HEADER_BYTES));
    return 0;
}
