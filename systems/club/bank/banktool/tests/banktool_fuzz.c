#include <stdlib.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/club/bank/banktool/tests/bkfx.h"

enum {
    HEADER_BYTES = 2,
    MAX_INPUT = 4096,
    ARENA_BYTES = 262144,
    TEXT_CAP = 32768,
    BUDGET = 24000,
    PAIRS = 12,
    N_TIMES = 4,
    N_SHAPES = 3,
    N_CALLERS = 5,
    REQUESTS_BEFORE_RESET = 1500
};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static bool g_ready;
static _Alignas(64) unsigned char g_arena_memory[ARENA_BYTES];
static char g_text[TEXT_CAP];
static char g_wrapped[MAX_INPUT * 2 + 512];

static const char *const k_keys[] = {"date",           "from_date", "to_date", "offset",      "include_archived",
                                     "beneficiary_id", "iban",      "amount",  "reason",      "due_date",
                                     "invoice_ids",    "status",    "request_id", "paid_date", "action"};
static const char k_invoices_template[] =
    "{\"beneficiary_id\":\"3b1f0c2e-8a47-4d55-b0c1-2e3f4a5b6c7d\",\"amount\":1,\"reason\":\"r\",\"due_date\":"
    "\"2026-12-05\",\"invoice_ids\":[";
static const char *const k_number_templates[] = {
    "{\"date\":\"2026-11-28\",\"offset\":",
    "{\"request_id\":",
    "{\"iban\":\"BG95EXMP12341012345678\",\"reason\":\"x\",\"due_date\":\"2026-12-05\",\"amount\":",
    "{\"status\":\"all\",\"offset\":",
    k_invoices_template,
};
static const char *const k_text_templates[] = {
    "{\"amount\":5,\"reason\":\"r\",\"due_date\":\"2026-12-05\",\"iban\":\"",
    "{\"beneficiary_id\":\"3b1f0c2e-8a47-4d55-b0c1-2e3f4a5b6c7d\",\"amount\":5,\"due_date\":\"2026-12-05\",\"reason\":\"",
    "{\"request_id\":1,\"paid_date\":\"",
    "{\"from_date\":\"",
    "{\"iban\":\"BG95EXMP12341012345678\",\"amount\":5,\"reason\":\"r\",\"due_date\":\"",
};
static const char k_number_bytes[] = "0123456789.-e+,";

static void require(bool holds) {
    if (!holds) abort();
}

static void seed_night(void) {
    int64_t first = bkfx_local("2026-11-28", 22, 0);
    uint32_t position;
    for (position = 0; position < PAIRS; position++) {
        require(bkfx_receipt(100u + position, first + (int64_t)position * 300, 1280 + (int32_t)position, position % 2u == 0 ? 100 : 0));
        require(bkfx_sale(500u + position, first + (int64_t)position * 300 + 60 + (position % 3u) * 900, 1280 + (int32_t)(position % 7u)));
    }
    require(bkfx_viva_up_to(bkfx_local("2026-11-29", 18, 0)));
    require(bkfx_receipts_up_to(bkfx_local("2026-11-29", 12, 30)));
}

static void seed_wallet(void) {
    require(bkfx_balance(100000000001u, 421035, 978, 1, bkfx_local("2026-11-30", 14, 5)));
    require(bkfx_balance(100000000002u, -500, 975, 0, bkfx_local("2026-11-30", 14, 5)));
    require(bkfx_payee(bkfx_ice_id, bkfx_ice_iban, "Ice supplier", "Example Ice Ltd", false));
    require(bkfx_payee(bkfx_sound_id, bkfx_sound_iban, "Звук под наем", "Example Audio Ltd", true));
    require(bkfx_txn(1, bkfx_local("2026-11-29", 10, 0), -1250, "Card fees"));
}

static void seed_invoices(void) {
    require(bkfx_unread_invoice(1) == 1);
    require(bkfx_invoice(2, 24580, bkfx_ice_iban) == 2);
    require(bkfx_invoice(3, 9900, bkfx_sound_iban) == 3);
    require(bkfx_invoice(4, 5000, NULL) == 4);
    require(bkfx_invoice_of(5, 5000, bkfx_ice_iban, INVOICES_KIND_CREDIT_NOTE, 0) == 5);
}

static void prepare(void) {
    bool is_error = true;
    require(bkfx_open(bkfx_local("2026-11-30", 14, 30)));
    seed_night();
    seed_wallet();
    seed_invoices();
    (void)bkfx_call("request_payment",
                    "{\"iban\":\"BG73TEST56781098765432\",\"amount\":99,\"reason\":\"Звук\",\"due_date\":\"2026-12-01\","
                    "\"invoice_ids\":[3]}",
                    &is_error);
    require(!is_error);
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
    require(tool->call(bkfx_ctx(), args, &text, &is_error));
    check_text(&text);
}

static int64_t now_choice(uint8_t pick) {
    if (pick % N_TIMES == 0) return bkfx_local("2026-11-30", 14, 30);
    if (pick % N_TIMES == 1) return bkfx_local("2026-07-07", 3, 30);
    if (pick % N_TIMES == 2) return 0;
    return bkfx_local("2099-12-31", 23, 59);
}

static char text_byte(uint8_t byte) {
    return byte < 0x20u || byte == 0x7Fu || byte == '"' || byte == '\\' ? 'x' : (char)byte;
}

static char number_byte(uint8_t byte) {
    return k_number_bytes[byte % (sizeof k_number_bytes - 1u)];
}

static void put_mapped(core_buf_t *out, const uint8_t *data, size_t size, bool number) {
    size_t position;
    for (position = 0; position < size; position++) core_buf_put_char(out, number ? number_byte(data[position]) : text_byte(data[position]));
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
    core_buf_put_str(out, core_str_from_cstr(chosen == count - 1u ? "]}" : "}"));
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
    if (!g_ready || payreq_count(bkfx_slice(PAYREQ_SLICE)) > REQUESTS_BEFORE_RESET) prepare();
    if (size < HEADER_BYTES || size > MAX_INPUT) return 0;
    bkfx_set_now(now_choice(data[1]));
    bkfx_set_caller((uint32_t)(data[1] % N_CALLERS));
    require(core_arena_init(&arena, g_arena_memory, sizeof g_arena_memory));
    call_tool(&banktool_toolset.tools[data[0] % banktool_toolset.n_tools],
              arguments(&arena, (uint8_t)(data[1] / N_TIMES), data + HEADER_BYTES, size - HEADER_BYTES));
    return 0;
}
