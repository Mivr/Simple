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
    HELD_LINES = 20,
    MATCHES_BEFORE_RESET = 12000,
    N_NUMBER_TEMPLATES = 12,
    N_TEXT_TEMPLATES = 12
};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static bool g_ready;
static _Alignas(64) unsigned char g_arena_memory[ARENA_BYTES];
static char g_text[TEXT_CAP];
static char g_wrapped[MAX_INPUT * 2 + 512];

typedef struct {
    const char *head;
    const char *tail;
} template_t;

static const char *const k_keys[] = {
    "month",     "account",     "label",       "kind",       "currency",  "iban",       "opened_date",
    "closed_date", "statement_id", "from_date",  "to_date",    "opening",   "closing",    "line_count",
    "md5",       "file_id",     "entered",     "source_file_id", "lines",  "action",     "line_ids",
    "cash_ids",  "invoice_ids", "request_ids", "amounts",    "reason",    "class",      "night",
    "payee",     "note",        "each",        "match_id",   "why",       "line_id",    "void_reason",
    "source",    "status",      "offset"};
static const template_t k_number_templates[] = {
    {"{\"account\":\"wallet\",\"statement_id\":", "}"},
    {"{\"account\":\"pay\",\"from_date\":\"2026-11-01\",\"to_date\":\"2026-11-30\",\"opening\":0,"
     "\"line_count\":1,\"closing\":",
     "}"},
    {"{\"statement_id\":1,\"lines\":[{\"booked_date\":\"2026-11-03\",\"bank_ref\":\"9\",\"seq\":1,\"amount\":",
     "}]}"},
    {"{\"statement_id\":2,\"lines\":[{\"booked_date\":\"2026-11-03\",\"bank_ref\":\"9\",\"amount\":1,\"seq\":",
     "}]}"},
    {"{\"account\":\"wallet\",\"statement_id\":1,\"file_id\":", "}"},
    {"{\"line_ids\":[21],\"amounts\":{\"line:21\":", "},\"reason\":\"refund\"}"},
    {"{\"line_ids\":[", "],\"reason\":\"fee\"}"},
    {"{\"line_ids\":[22],\"invoice_ids\":[", "]}"},
    {"{\"cash_ids\":[1],\"request_ids\":[", "],\"each\":false}"},
    {"{\"match_id\":", ",\"why\":\"wrong\"}"},
    {"{\"line_id\":", ",\"void_reason\":\"other\"}"},
    {"{\"month\":\"2026-11\",\"source\":\"cash\",\"status\":\"all\",\"offset\":", "}"},
};
static const template_t k_text_templates[] = {
    {"{\"month\":\"", "\"}"},
    {"{\"account\":\"wallet\",\"label\":\"", "\"}"},
    {"{\"label\":\"x\",\"kind\":\"bank\",\"currency\":\"EUR\",\"opened_date\":\"2026-01-01\",\"iban\":\"", "\"}"},
    {"{\"statement_id\":1,\"lines\":[{\"booked_date\":\"2026-11-04\",\"amount\":2,\"seq\":2,\"name\":\"Ann\","
     "\"bank_ref\":\"",
     "\"}]}"},
    {"{\"statement_id\":1,\"lines\":[{\"booked_date\":\"2026-11-05\",\"amount\":-2,\"bank_ref\":\"77\","
     "\"seq\":3,\"reference\":\"",
     "\"}]}"},
    {"{\"account\":\"pay\",\"from_date\":\"2026-11-01\",\"opening\":0,\"closing\":0,\"line_count\":0,"
     "\"to_date\":\"",
     "\"}"},
    {"{\"line_ids\":[21,22],\"cash_ids\":[2],\"reason\":\"", "\"}"},
    {"{\"line_ids\":[22],\"reason\":\"other\",\"note\":\"", "\"}"},
    {"{\"line_ids\":[23],\"reason\":\"undocumented\",\"class\":\"shift_pay\",\"night\":\"2026-11-03\","
     "\"payee\":\"",
     "\"}"},
    {"{\"match_id\":1,\"why\":\"", "\"}"},
    {"{\"month\":\"2026-11\",\"source\":\"", "\"}"},
    {"{\"from_date\":\"2026-11-01\",\"account\":\"bank\",\"to_date\":\"", "\"}"},
};
static const char k_number_bytes[] = "0123456789.-e+,";

_Static_assert(sizeof k_number_templates / sizeof k_number_templates[0] == N_NUMBER_TEMPLATES, "all number templates");
_Static_assert(sizeof k_text_templates / sizeof k_text_templates[0] == N_TEXT_TEMPLATES, "all text templates");

static void require(bool holds) {
    if (!holds) abort();
}

static void prepare_matching(void) {
    require(btfx_account("bank", BANKBOOK_ACCOUNT_BANK, BTFX_EUR, "BG51EXMP96611020345678", "2025-01-01") == 3);
    require(btfx_statement(3, "2026-11-01", "2026-11-30", 0, 0, 0) == 3);
    require(btfx_bank_line(3, "2026-11-20", -24580, BANKBOOK_KIND_TRANSFER_OUT, 21, "Example Ice Ltd",
                           "Invoice 1234", "BG95EXMP12341012345678") == HELD_LINES + 1u);
    require(btfx_bank_line(3, "2026-11-21", -2500, BANKBOOK_KIND_TRANSFER_OUT, 22, "Crew", "Advance",
                           "BG83EXMP77771012345678") == HELD_LINES + 2u);
    require(btfx_line(3, "2026-11-22", 6000, 23) == HELD_LINES + 3u);
    require(btfx_line(3, "2026-11-23", -30, 24) == HELD_LINES + 4u);
    require(btfx_settle(HELD_LINES + 4u, RECON_REASON_FEE) == 1);
    require(btfx_cash("2026-11-05", 1500, LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_SUPPLIES, "Shop") == 1);
    require(btfx_cash("2026-11-06", 450, LEDGER_OUT, LEDGER_KIND_CORRECTION, LEDGER_CATEGORY_COUNT_RECONCILIATION,
                      NULL) == 2);
    require(btfx_invoice(24580, BTFX_EUR, INVOICES_KIND_INVOICE, "Example Ice Ltd", "1234", "BG95EXMP12341012345678") ==
            4);
    require(btfx_invoice(1500, BTFX_EUR, INVOICES_KIND_INVOICE, "Shop Ltd", "S1", NULL) == 5);
    require(btfx_link(5, INVOICES_PAID_BY_LEDGER, 1));
    require(btfx_request(2500, "BG83EXMP77771012345678", "2026-11-15") == 1);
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
    prepare_matching();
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
    if (!g_ready || btfx_book()->n_lines > LINES_BEFORE_RESET || btfx_matches() > MATCHES_BEFORE_RESET) prepare();
    if (size < HEADER_BYTES || size > MAX_INPUT) return 0;
    btfx_set_now(now_choice(data[1]));
    require(core_arena_init(&arena, g_arena_memory, sizeof g_arena_memory));
    call_tool(&booktool_toolset.tools[data[0] % booktool_toolset.n_tools],
              arguments(&arena, (uint8_t)(data[1] / N_TIMES), data + HEADER_BYTES, size - HEADER_BYTES));
    return 0;
}
