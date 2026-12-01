#include <stdlib.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/club/books/closetool/tests/ctfx.h"

enum {
    HEADER_BYTES = 2,
    MAX_INPUT = 4096,
    ARENA_BYTES = 262144,
    TEXT_CAP = 32768,
    N_TIMES = 3,
    N_SHAPES = 3,
    CALLS_BEFORE_RESET = 20000,
    N_NUMBER_TEMPLATES = 12,
    N_TEXT_TEMPLATES = 12
};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static bool g_ready;
static uint32_t g_calls;
static _Alignas(64) unsigned char g_arena_memory[ARENA_BYTES];
static char g_text[TEXT_CAP];
static char g_wrapped[MAX_INPUT * 2 + 512];

typedef struct {
    const char *head;
    const char *tail;
} template_t;

static const char *const k_keys[] = {
    "month",   "item",     "mark",      "account",   "device",       "kind",          "note",      "label",
    "vendor",  "register", "mirror",    "pos_register", "serial",    "fiscal_memory", "from_date", "to_date",
    "source",  "currency", "figures",   "other_groups", "first_z",   "last_z",        "z_count",   "file_id",
    "review",  "checked",  "eik",       "class",     "view",         "part",          "offset",    "reason"};
static const template_t k_number_templates[] = {
    {"{\"month\":\"2026-11\",\"part\":\"bank_lines\",\"offset\":", "}"},
    {"{\"device\":\"bar-1\",\"month\":\"2026-11\",\"kind\":\"payments\",\"figures\":{\"cash\":", "},\"file_id\":1402}"},
    {"{\"device\":\"bar-1\",\"month\":\"2026-11\",\"kind\":\"vat\",\"figures\":{\"group_b\":1,\"vat\":",
     "},\"file_id\":1403,\"checked\":true}"},
    {"{\"device\":\"door-1\",\"month\":\"2026-11\",\"kind\":\"vat\",\"source\":\"zsum\",\"figures\":{},\"first_z\":",
     ",\"last_z\":300,\"z_count\":3}"},
    {"{\"device\":\"door-1\",\"month\":\"2026-12\",\"kind\":\"payments\",\"source\":\"zsum\",\"figures\":{},"
     "\"first_z\":1,\"last_z\":9,\"z_count\":",
     "}"},
    {"{\"device\":\"bar-1\",\"month\":\"2026-11\",\"kind\":\"payments\",\"figures\":{},\"file_id\":", "}"},
    {"{\"label\":\"bar-7\",\"vendor\":\"daisy\",\"register\":\"bar\",\"mirror\":\"pos\",\"serial\":\"X7\","
     "\"from_date\":\"2026-12-01\",\"pos_register\":",
     "}"},
    {"{\"device\":", ",\"label\":\"bar-8\"}"},
    {"{\"month\":\"2026-11\",\"part\":\"cash\",\"offset\":", "}"},
    {"{\"month\":\"2026-11\",\"part\":\"purchases\",\"offset\":", "}"},
    {"{\"eik\":", ",\"class\":\"stock\"}"},
    {"{\"month\":\"2026-11\",\"item\":\"fiscal\",\"mark\":\"waive\",\"note\":\"n\",\"device\":", "}"},
};
static const template_t k_text_templates[] = {
    {"{\"month\":\"", "\"}"},
    {"{\"month\":\"2026-11\",\"item\":\"", "\",\"mark\":\"waive\",\"note\":\"x\"}"},
    {"{\"month\":\"2026-11\",\"item\":\"shifts\",\"mark\":\"waive\",\"note\":\"", "\"}"},
    {"{\"month\":\"2026-11\",\"item\":\"statements\",\"mark\":\"waive\",\"note\":\"x\",\"account\":\"", "\"}"},
    {"{\"label\":\"", "\",\"vendor\":\"datecs\",\"register\":\"door\",\"mirror\":\"none\",\"serial\":\"D9\","
                      "\"from_date\":\"2026-12-01\"}"},
    {"{\"device\":\"door-1\",\"to_date\":\"", "\"}"},
    {"{\"device\":\"bar-1\",\"month\":\"2026-11\",\"kind\":\"vat\",\"figures\":{\"rate_b\":\"", "\"},\"file_id\":3}"},
    {"{\"device\":\"bar-1\",\"month\":\"2026-11\",\"kind\":\"vat\",\"figures\":{},\"file_id\":3,\"review\":[\"",
     "\"]}"},
    {"{\"eik\":\"", "\",\"class\":\"rent\"}"},
    {"{\"month\":\"2026-11\",\"view\":\"", "\"}"},
    {"{\"month\":\"2026-11\",\"part\":\"", "\"}"},
    {"{\"month\":\"2026-11\",\"reason\":\"", "\"}"},
};
static const char k_number_bytes[] = "0123456789.-e+,";

_Static_assert(sizeof k_number_templates / sizeof k_number_templates[0] == N_NUMBER_TEMPLATES, "all number templates");
_Static_assert(sizeof k_text_templates / sizeof k_text_templates[0] == N_TEXT_TEMPLATES, "all text templates");

static void require(bool holds) {
    if (!holds) abort();
}

static void prepare(void) {
    require(ctfx_november());
    require(ctfx_close_month("2026-10-01", ctfx_local("2026-11-09", 12, 0)));
    g_calls = 0;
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
    require(written.len > 0 && written.len <= CLOSETOOL_TEXT_BUDGET);
    require(written.ptr[written.len - 1u] == '\n');
    require(memchr(written.ptr, 0, written.len) == NULL);
    require(valid_utf8(written));
}

static void call_tool(const mcp_tool_t *tool, const json_value_t *args) {
    core_buf_t text;
    bool is_error = false;
    require(core_buf_init(&text, g_text, sizeof g_text));
    require(tool->call(ctfx_ctx(), args, &text, &is_error));
    check_text(&text);
    if (strncmp(g_text, "Refused: ", strlen("Refused: ")) == 0) require(is_error);
    if (strncmp(g_text, "Not ", strlen("Not ")) == 0 && strncmp(g_text, "Not available", 13) != 0) require(is_error);
}

static int64_t now_choice(uint8_t pick) {
    if (pick % N_TIMES == 0) return ctfx_local("2026-12-06", 10, 0);
    if (pick % N_TIMES == 1) return ctfx_local("2026-12-09", 18, 40);
    return ctfx_local("2099-12-31", 23, 59);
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

static void put_template(core_buf_t *out, const template_t *chosen, const uint8_t *data, size_t size, bool number) {
    core_buf_put_str(out, core_str_from_cstr(chosen->head));
    put_mapped(out, data, size, number);
    core_buf_put_str(out, core_str_from_cstr(chosen->tail));
}

static core_str_t wrapped(uint8_t pick, const uint8_t *data, size_t size) {
    core_buf_t out;
    require(core_buf_init(&out, g_wrapped, sizeof g_wrapped));
    if (pick % N_SHAPES == 0) {
        put_keyed(&out, (uint8_t)(pick / N_SHAPES), data, size);
    } else if (pick % N_SHAPES == 1) {
        put_template(&out, &k_number_templates[pick / N_SHAPES % N_NUMBER_TEMPLATES], data, size, true);
    } else {
        put_template(&out, &k_text_templates[pick / N_SHAPES % N_TEXT_TEMPLATES], data, size, false);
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
    if (!g_ready || g_calls >= CALLS_BEFORE_RESET) prepare();
    if (size < HEADER_BYTES || size > MAX_INPUT) return 0;
    g_calls++;
    ctfx_set_now(now_choice(data[1]));
    require(core_arena_init(&arena, g_arena_memory, sizeof g_arena_memory));
    call_tool(&closetool_toolset.tools[data[0] % closetool_toolset.n_tools],
              arguments(&arena, (uint8_t)(data[1] / N_TIMES), data + HEADER_BYTES, size - HEADER_BYTES));
    return 0;
}
