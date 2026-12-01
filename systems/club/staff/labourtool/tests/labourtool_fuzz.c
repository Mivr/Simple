#include <stdlib.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/club/staff/labourtool/tests/ltfx.h"

enum {
    HEADER_BYTES = 2,
    MAX_INPUT = 4096,
    ARENA_BYTES = 262144,
    TEXT_CAP = 32768,
    BUDGET = 24000,
    N_TIMES = 4,
    N_SHAPES = 3,
    CONTRACTS_BEFORE_RESET = 48,
    ANA = 1,
    BAR_A = 2,
    CAI = 3
};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static bool g_ready;
static _Alignas(64) unsigned char g_arena_memory[ARENA_BYTES];
static char g_text[TEXT_CAP];
static char g_wrapped[MAX_INPUT * 2 + 512];

static const char *const k_keys[] = {"contract",     "person",        "kind",          "daily_hours",
                                     "start_date",   "end_date",      "reference_months", "period_start",
                                     "break_minutes", "register_date", "medical_date",  "night_worker",
                                     "position",     "role",          "month",         "to_month",
                                     "offset",       "date",          "from_date",     "to_date",
                                     "part",         "action"};
static const char *const k_number_templates[] = {
    "{\"contract\":1,\"daily_hours\":",
    "{\"person\":2,\"kind\":\"part_time\",\"start_date\":\"2027-01-01\",\"daily_hours\":",
    "{\"month\":\"2026-11\",\"offset\":",
    "{\"from_date\":\"2026-11-01\",\"to_date\":\"2026-11-20\",\"offset\":",
    "{\"contract\":1,\"reference_months\":",
    "{\"month\":\"2026-11\",\"part\":\"hours\",\"offset\":",
    "{\"person\":",
};
static const char *const k_text_templates[] = {
    "{\"month\":\"",
    "{\"month\":\"2026-11\",\"to_month\":\"",
    "{\"date\":\"",
    "{\"position\":\"Bar\",\"role\":\"",
    "{\"contract\":2,\"end_date\":\"",
    "{\"person\":2,\"kind\":\"civil\",\"start_date\":\"",
    "{\"month\":\"2026-11\",\"part\":\"",
    "{\"person\":\"",
};
static const char k_number_bytes[] = "0123456789.-e+,";

static void require(bool holds) {
    if (!holds) abort();
}

static bool shift(unsigned event, const char *night, int hour, int minutes, uint32_t person, bool fixed) {
    ltfx_shift_t record = {event, night, hour, 0, minutes, LTFX_BAR, person, fixed};
    return ltfx_shift(&record);
}

static void prepare(void) {
    contracts_contract_t bar = ltfx_contract(BAR_A, CONTRACTS_PART_TIME, "2026-10-01", 240);
    contracts_contract_t owner = ltfx_contract(ANA, CONTRACTS_OWNER, "2025-03-01", 0);
    bar.reference_months = 1;
    bar.period_start_day = ltfx_day("2026-11-01");
    require(ltfx_open(ltfx_local("2026-11-25", 12, 0)));
    require(ltfx_person("Ana Petrova", "ana@example.test") == ANA);
    require(ltfx_person("Bar A", "bar-a@example.test") == BAR_A);
    require(ltfx_person("Cai Sample", "cai@example.test") == CAI);
    require(ltfx_put(&owner) && ltfx_put(&bar));
    require(shift(1, "2026-11-06", 22, 480, BAR_A, true) && shift(2, "2026-11-07", 14, 240, BAR_A, false));
    require(shift(3, "2026-11-07", 23, 120, CAI, true) && shift(4, "2026-11-13", 22, 480, ANA, true));
    require(ltfx_receipts(ltfx_day("2026-11-07"), SALES_REG_BAR, 11, 50, 900));
    require(ltfx_receipts(ltfx_day("2026-11-13"), SALES_REG_DOOR, 12, 3, 1000));
    require(ltfx_unmirrored_device(SALES_REG_DOOR, ltfx_day("2026-11-10")));
    ltfx_set_caller(ANA);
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
    require(tool->call(ltfx_ctx(), args, &text, &is_error));
    check_text(&text);
    if (strncmp(g_text, "Refused: ", strlen("Refused: ")) == 0) require(is_error);
    if (strncmp(g_text, "Not ", strlen("Not ")) == 0 && strncmp(g_text, "Not declared", 12) != 0) {
        require(is_error);
    }
}

static int64_t now_choice(uint8_t pick) {
    if (pick % N_TIMES == 0) return ltfx_local("2026-11-25", 12, 0);
    if (pick % N_TIMES == 1) return ltfx_local("2026-12-03", 9, 30);
    if (pick % N_TIMES == 2) return 0;
    return ltfx_local("2099-12-31", 23, 59);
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
    size_t count = sizeof k_number_templates / sizeof k_number_templates[0];
    core_buf_put_str(out, core_str_from_cstr(k_number_templates[pick % count]));
    put_mapped(out, data, size, true);
    core_buf_put_char(out, '}');
}

static void put_text_template(core_buf_t *out, uint8_t pick, const uint8_t *data, size_t size) {
    size_t count = sizeof k_text_templates / sizeof k_text_templates[0];
    core_buf_put_str(out, core_str_from_cstr(k_text_templates[pick % count]));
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
    if (!g_ready || ltfx_contracts()->n_contracts > CONTRACTS_BEFORE_RESET) prepare();
    if (size < HEADER_BYTES || size > MAX_INPUT) return 0;
    ltfx_set_now(now_choice(data[1]));
    require(core_arena_init(&arena, g_arena_memory, sizeof g_arena_memory));
    call_tool(&labourtool_toolset.tools[data[0] % labourtool_toolset.n_tools],
              arguments(&arena, (uint8_t)(data[1] / N_TIMES), data + HEADER_BYTES, size - HEADER_BYTES));
    return 0;
}
