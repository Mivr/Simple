#include <stdlib.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/club/invoices/invtool/tests/itfx.h"

enum {
    HEADER_BYTES = 2,
    MAX_INPUT = 4096,
    ARENA_BYTES = 262144,
    BUDGET = 24000,
    N_TIMES = 4,
    N_SHAPES = 3,
    N_CALLERS = 5,
    RECORDS_BEFORE_RESET = 96
};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static bool g_ready;
static _Alignas(64) unsigned char g_arena_memory[ARENA_BYTES];
static char g_text[ITFX_TEXT_CAP];
static char g_wrapped[MAX_INPUT * 2 + 512];

static const char *const k_keys[] = {
    "drive_file_id", "path",           "md5",          "size_bytes",     "mime_type",  "modified_utc_s",
    "include_unreadable", "offset",    "invoice_id",   "outcome",        "reason",     "supplier_name",
    "supplier_eik",  "supplier_vat_number", "iban",    "bic",            "invoice_number", "issue_date",
    "due_date",      "net",            "gross",        "currency",       "payment_method", "document_kind",
    "paid_on_document", "confidence",  "needs_review", "extractors",     "status",     "from_date",
    "to_date",       "supplier",       "cash_entry_id", "paid_elsewhere", "action"};
static const char k_file_size[] =
    "{\"drive_file_id\":\"F\",\"path\":\"p\",\"md5\":\"0123456789abcdef0123456789abcdef\",\"mime_type\":\"\","
    "\"size_bytes\":";
static const char k_file_path[] =
    "{\"drive_file_id\":\"F\",\"md5\":\"00112233445566778899aabbccddeeff\",\"size_bytes\":3,\"mime_type\":\"x\","
    "\"path\":\"";
static const char *const k_number_templates[] = {
    "{\"invoice_id\":",
    "{\"status\":\"all\",\"offset\":",
    "{\"invoice_id\":3,\"outcome\":\"read\",\"gross\":",
    "{\"invoice_id\":2,\"net\":",
    "{\"invoice_id\":2,\"cash_entry_id\":",
    k_file_size,
};
static const char *const k_text_templates[] = {
    "{\"invoice_id\":2,\"supplier_name\":\"",
    "{\"invoice_id\":2,\"iban\":\"",
    "{\"invoice_id\":4,\"outcome\":\"read\",\"supplier_eik\":\"",
    "{\"invoice_id\":5,\"reason\":\"",
    "{\"invoice_id\":2,\"paid_elsewhere\":\"",
    "{\"status\":\"unpaid\",\"supplier\":\"",
    k_file_path,
};
static const char k_number_bytes[] = "0123456789.-e+";

static void require(bool succeeded) {
    if (!succeeded) abort();
}

static void seed_links(void) {
    uint32_t request = itfx_request(4530, itfx_day("2026-12-10"));
    require(request == 1 && itfx_link(6, INVOICES_PAID_BY_REQUEST, request));
    require(itfx_requests(1) && itfx_cancel_request(2) && itfx_link(7, INVOICES_PAID_BY_REQUEST, 2));
    require(itfx_cash(itfx_day("2026-11-20"), 4530, LEDGER_OUT, LEDGER_KIND_EXPENSE, "Lemon Stall") == 1);
    require(itfx_cash(itfx_day("2026-11-21"), 1000, LEDGER_IN, LEDGER_KIND_INCOME, "Bar") == 2);
    require(itfx_link(8, INVOICES_PAID_BY_LEDGER, 1) && itfx_void_cash(1));
}

static void prepare(void) {
    require(itfx_open(itfx_local("2026-12-06", 12, 0)));
    require(itfx_filler(1) == 1);
    require(itfx_invoice(2, "204123454", "2026-11-20", "45.30", "\"payment_method\":\"cash\"") == 2);
    require(itfx_invoice(3, "175032867", "2026-11-02", "855.43", "\"currency\":\"BGN\",\"needs_review\":[\"net\"]") ==
            3);
    require(itfx_invoice(4, "204123454", "2026-11-03", "-1", "\"document_kind\":\"credit_note\"") == 4);
    require(itfx_invoice(5, "204123454", "2026-11-03", "1", "\"iban\":\"BG31XMPL96611012345679\"") == 5);
    require(itfx_invoice(6, "301186429", "2026-11-04", "10", "\"iban\":\"BG31XMPL96611012345678\"") == 6);
    require(itfx_invoice(7, "301186429", "2026-11-05", "11", "") == 7);
    require(itfx_invoice(8, "301186429", "2026-11-06", "45.30", "\"payment_method\":\"cash\"") == 8);
    seed_links();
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
    require(tool->call(itfx_ctx(), args, &text, &is_error));
    check_text(&text);
}

static int64_t now_choice(uint8_t pick) {
    if (pick % N_TIMES == 0) return itfx_local("2026-12-06", 12, 0);
    if (pick % N_TIMES == 1) return itfx_local("2027-03-07", 3, 30);
    if (pick % N_TIMES == 2) return 0;
    return itfx_local("2099-12-31", 23, 59);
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

static void put_template(core_buf_t *out, const char *start, const uint8_t *data, size_t size, bool number) {
    core_buf_put_str(out, core_str_from_cstr(start));
    put_mapped(out, data, size, number);
    core_buf_put_str(out, core_str_from_cstr(number ? "}" : "\"}"));
}

static core_str_t wrapped(uint8_t pick, const uint8_t *data, size_t size) {
    size_t numbers = sizeof k_number_templates / sizeof k_number_templates[0];
    size_t texts = sizeof k_text_templates / sizeof k_text_templates[0];
    uint8_t which = (uint8_t)(pick / N_SHAPES);
    core_buf_t out;
    require(core_buf_init(&out, g_wrapped, sizeof g_wrapped));
    if (pick % N_SHAPES == 0) {
        put_keyed(&out, which, data, size);
    } else if (pick % N_SHAPES == 1) {
        put_template(&out, k_number_templates[which % numbers], data, size, true);
    } else {
        put_template(&out, k_text_templates[which % texts], data, size, false);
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
    if (!g_ready || itfx_ctx()->invoices == NULL || itfx_ctx()->invoices->n_records > RECORDS_BEFORE_RESET) prepare();
    if (size < HEADER_BYTES || size > MAX_INPUT) return 0;
    itfx_set_now(now_choice(data[1]));
    itfx_set_caller((uint32_t)(data[1] % N_CALLERS));
    require(core_arena_init(&arena, g_arena_memory, sizeof g_arena_memory));
    call_tool(&invtool_toolset.tools[data[0] % invtool_toolset.n_tools],
              arguments(&arena, (uint8_t)(data[1] / N_TIMES), data + HEADER_BYTES, size - HEADER_BYTES));
    return 0;
}
