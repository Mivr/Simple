#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/books/booktool/tests/btfx.h"

enum { TOOLS = 10, ARENA_BYTES = 1048576, TEXT_BYTES = 65536, BODY_BYTES = 131072, WRITE_CAP = 4096 };

typedef struct {
    const char *name;
    const char *title;
    uint8_t flags;
    const char *action;
    const char *summary;
} tool_row_t;

static const tool_row_t k_rows[TOOLS] = {
    {"list_bank_accounts", "List bank accounts", MCP_TOOL_READ_ONLY, "accounts",
     "Accounts with each month's statement coverage and last balance."},
    {"set_bank_account", "Add or change a bank account", 0, "set_account",
     "Add an account or change its label or open and close days."},
    {"submit_bank_statement", "Submit a bank statement", MCP_TOOL_IDEMPOTENT, "submit_statement",
     "Record one statement of an account (for the reader)."},
    {"submit_bank_lines", "Submit bank statement lines", MCP_TOOL_IDEMPOTENT, "submit_lines",
     "Record up to 50 lines of a statement (for the reader)."},
    {"list_bank_lines", "List bank lines or cash entries", MCP_TOOL_READ_ONLY, "lines",
     "Bank lines or cash entries with how each is matched."},
    {"suggest_matches", "Suggest matches", MCP_TOOL_READ_ONLY, "suggest", "Proposed matches for a month's unmatched money."},
    {"apply_certain_matches", "Apply certain suggestions", 0, "apply_suggestions",
     "Make every match that suggest marks certain."},
    {"match_money", "Match money to documents", 0, "match", "Explain money by invoices, requests or a reason; must balance."},
    {"dissolve_match", "Dissolve a match", MCP_TOOL_DESTRUCTIVE, "unmatch", "Dissolve a wrong match; it stays listed."},
    {"void_bank_entry", "Take a bank line or statement out of the books", MCP_TOOL_DESTRUCTIVE, "void",
     "Take a duplicated or wrong line or statement out of the books."},
};

static const char *const k_descriptions[TOOLS] = {
    "Lists the venue's bank and payment accounts with the days each opened and closed, and for each of the last "
    "three months (or the month given) whether its statements cover every active day, chain their balances, hold "
    "all their lines and have their file for the accountant. Shows the closing balance of the last statement. Reads "
    "only.",
    "Adds a bank or payment account the venue holds or held, or changes one: give label (short, used in file names), "
    "kind (bank, payment_institution, acquirer_wallet or other), currency, iban and opened_date to add; give account "
    "and any of label, opened_date and closed_date to change. Set closed_date when the account is closed: its last "
    "statement must end that day with a balance of 0.00. Kind, currency and IBAN cannot change; an account opened "
    "again is added as a new one. The change is immediate and lives only in this system.",
    "For the papers reader, or a person typing a short statement: records one statement of one account (from_date, "
    "to_date, opening and closing balance, the number of lines it holds after daily sums, and the md5 of the parsed "
    "file) and, optionally, file_id: the invoices file record of the statement document to give the accountant. "
    "Submit the lines with submit_lines. The same statement again changes nothing; for a held statement only file_id "
    "can be set. Refused for a closed month or days the account was not active.",
    "For the papers reader: records up to 50 lines of a statement recorded with submit_statement. Each line gives "
    "booked_date, amount (signed, in the account's currency: money in positive, out negative), bank_ref (the bank's "
    "id of the row; for rows without one, the reader's derived id), seq (its position in the statement), and "
    "optionally value_date, balance_after, kind, subtype, rows and night (for a nightly sum of card credits or their "
    "fees), name, reference and party_account. A line already held with the same content changes nothing; with "
    "other content it is refused, and the others are still recorded. Texts longer than 140 bytes are cut. The answer "
    "lists what was recorded and refused, and whether the statement is now complete.",
    "Lists the bank lines of a month (or a date range of at most 62 days) with how each is matched, or, with source c"
    "ash, the cash ledger entries taken out or put in with how each is explained. Filter by account and by status: un"
    "matched (default), matched or all. Ids are what match takes. Totals first: lines, money in and out, and what is "
    "still unmatched. Reads only.",
    "Proposes how to match the unmatched money of a month: for each bank line or cash entry taken out, the candidates"
    " with why (same IBAN and amount as an unpaid invoice or a payment request, invoices of that IBAN that add up to "
    "the amount, the other side of a transfer between own accounts, a cash deposit, a fee row, a day of card settleme"
    "nts), and whether the candidate is certain. Certain ones can be applied together with apply_suggestions. Reads o"
    "nly.",
    "Applies, for one month, every suggestion that suggest marks certain (transfers between own accounts, cash deposi"
    "ts, fee rows, card settlement nights, a single matching payment request, cash entries already linked to invoices"
    ", cash count corrections), as if match had been called for each. Refused for a closed month. Answers how many ma"
    "tches were made and lists what is still unmatched. The change is immediate; dissolve a wrong match with unmatch.",
    "Explains money: give bank line ids and/or cash entry ids, and what explains them: invoice ids, payment request i"
    "ds and/or one reason (fee, card_income, salary, owner, own_transfer, refund, undocumented with class shift_pay, "
    "purchase or other, or other with a note; contributions, vat, other_tax, count_difference). Amounts are euro and "
    "default to what is still open on each item; give amounts to split (a partial payment). The match must balance: m"
    "oney in equals what explains it, to the cent; an own transfer is two bank lines of opposite sign, or one line wi"
    "th reason own_transfer while the other side is still in transit. With each true, every listed money item gets it"
    "s own match with the same reason. When an invoice is fully paid by its matches, it is linked to the cash entry, "
    "or as paid by bank, if it has no payment link yet; a completed match marks a payment request paid. Refused for c"
    "losed months. The change is immediate and lives only in this system; dissolve a wrong match with unmatch.",
    "Dissolves a match that was wrong: its money and documents count as unmatched again; the match stays listed as di"
    "ssolved with the reason. Payment links made in step with it (an invoice marked paid by bank or linked to the cas"
    "h entry) are removed when they still point to it; a payment request marked paid stays paid. Refused for a closed"
    " month. The change is immediate and cannot be undone; match again instead.",
    "Takes a duplicated or wrongly imported bank line, or a whole statement with its lines, out of the books: give li"
    "ne_id or statement_id and void_reason (duplicate, wrong_import or other). It stays listed as voided and counts n"
    "owhere (coverage, sums, matching). Refused for a line in a live match (dissolve it with unmatch first) and for a"
    " closed month. The change is immediate and cannot be undone; submit the line again with a new bank_ref if needed"
    ".",
};

static const char k_account_schema[] =
    "{\"type\":\"string\",\"minLength\":1,\"maxLength\":20,\"description\":\"An account's label or id, as accounts "
    "shows them.\"}";
static const char k_statement_schema[] =
    "{\"type\":\"integer\",\"minimum\":1,\"maximum\":1024,\"description\":\"A statement id, as submit_statement and "
    "accounts show it.\"}";
static const char k_month_schema[] =
    "{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"description\":\"A month as YYYY-MM. Default: the last "
    "three months (accounts), the previous month (lines, suggest); required by apply_suggestions.\"}";
static const char k_from_schema[] =
    "{\"type\":\"string\",\"minLength\":10,\"maxLength\":10,\"description\":\"YYYY-MM-DD: the first day of the "
    "statement, or of the range listed.\"}";
static const char k_to_schema[] =
    "{\"type\":\"string\",\"minLength\":10,\"maxLength\":10,\"description\":\"YYYY-MM-DD: the last day of the "
    "statement, or of the range listed (at most 62 days).\"}";

static const char k_source_schema[] =
    "{\"type\":\"string\",\"enum\":[\"bank\",\"cash\"],\"description\":\"bank lines (default) or cash ledger "
    "entries.\"}";
static const char k_offset_schema[] =
    "{\"type\":\"integer\",\"minimum\":0,\"maximum\":16384,\"description\":\"Lines or items to skip; the last "
    "line of a cut answer gives it.\"}";

static const char k_summary[] =
    "Bank accounts, their statements and lines (the papers reader submits them), and matches that explain bank lines "
    "and cash entries by invoices, payment requests or reasons. Changes are immediate and stay in this system; it "
    "never moves money.";
static const char k_list[] = "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\",\"params\":{}}";
static const char k_call[] =
    "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/call\",\"params\":{\"name\":\"books\",\"arguments\":"
    "{\"action\":\"accounts\",\"month\":\"2026-11\"}}}";

static _Alignas(64) unsigned char g_arena_memory[ARENA_BYTES];
static char g_text_memory[TEXT_BYTES];
static char g_body_memory[BODY_BYTES];
static char g_written[2][WRITE_CAP];
static const json_value_t *g_schemas[TOOLS];
static core_arena_t g_arena;
static mcp_action_t g_actions[TOOLS];
static mcp_family_t g_family;
static mcp_toolset_t g_set;
static mcp_server_t g_server;
static core_buf_t g_body;

static bool str_is(core_str_t value, const char *expected) {
    size_t length = strlen(expected);
    return value.len == length && memcmp(value.ptr, expected, length) == 0;
}

static bool parse_schemas(void) {
    size_t position;
    if (!core_arena_init(&g_arena, g_arena_memory, sizeof g_arena_memory)) return false;
    for (position = 0; position < TOOLS; position++) {
        if (json_parse(&g_arena, booktool_toolset.tools[position].input_schema, NULL, &g_schemas[position], NULL) !=
            JSON_OK) {
            return false;
        }
    }
    return true;
}

static const json_value_t *property(size_t tool, const char *name) {
    return json_obj_get(json_obj_get(g_schemas[tool], core_str_from_cstr("properties")), core_str_from_cstr(name));
}

static bool property_is(size_t tool, const char *name, const char *expected) {
    core_buf_t written;
    if (!core_buf_init(&written, g_written[0], WRITE_CAP) || !json_write(&written, property(tool, name))) return false;
    return strcmp(core_buf_cstr(&written), expected) == 0;
}

static void t_the_toolset_is_books_with_ten_tools_in_contract_order(ctest_t *test) {
    size_t position;
    CHECK(test, strcmp(booktool_toolset.name, "books") == 0);
    CHECK_EQ_U64(test, booktool_toolset.n_tools, TOOLS);
    CHECK_EQ_U64(test, booktool_toolset.ctx_bytes, sizeof(booktool_ctx_t));
    for (position = 0; position < TOOLS && position < booktool_toolset.n_tools; position++) {
        const mcp_tool_t *tool = &booktool_toolset.tools[position];
        CHECK(test, str_is(tool->name, k_rows[position].name));
        CHECK(test, str_is(tool->title, k_rows[position].title));
        CHECK_EQ_U64(test, tool->flags, k_rows[position].flags);
        CHECK(test, str_is(tool->description, k_descriptions[position]));
        CHECK(test, tool->call != NULL);
    }
}

static void t_every_schema_is_a_closed_object_without_action(ctest_t *test) {
    size_t position;
    CHECK(test, parse_schemas());
    for (position = 0; position < TOOLS; position++) {
        bool open = true;
        CHECK(test, json_get_bool(json_obj_get(g_schemas[position], core_str_from_cstr("additionalProperties")), &open));
        CHECK(test, !open);
        CHECK(test, property(position, "action") == NULL);
    }
}

static void t_shared_properties_have_one_sub_schema(ctest_t *test) {
    CHECK(test, parse_schemas());
    CHECK(test, property_is(0, "month", k_month_schema));
    CHECK(test, property_is(1, "account", k_account_schema));
    CHECK(test, property_is(2, "account", k_account_schema));
    CHECK(test, property_is(3, "account", k_account_schema));
    CHECK(test, property_is(2, "statement_id", k_statement_schema));
    CHECK(test, property_is(3, "statement_id", k_statement_schema));
    CHECK(test, property_is(2, "from_date", k_from_schema));
    CHECK(test, property_is(2, "to_date", k_to_schema));
}

static void t_the_matching_actions_share_their_sub_schemas(ctest_t *test) {
    size_t tool;
    CHECK(test, parse_schemas());
    for (tool = 4; tool <= 6; tool++) {
        CHECK(test, property_is(tool, "month", k_month_schema));
        CHECK(test, property_is(tool, "account", k_account_schema));
    }
    CHECK(test, property_is(4, "from_date", k_from_schema));
    CHECK(test, property_is(4, "to_date", k_to_schema));
    CHECK(test, property_is(4, "source", k_source_schema));
    CHECK(test, property_is(5, "source", k_source_schema));
    CHECK(test, property_is(4, "offset", k_offset_schema));
    CHECK(test, property_is(5, "offset", k_offset_schema));
    CHECK(test, property_is(9, "statement_id", k_statement_schema));
    CHECK(test, property(7, "month") == NULL);
    CHECK(test, property(8, "match_id") != NULL);
}

static void build_family(void) {
    size_t position;
    for (position = 0; position < TOOLS; position++) {
        g_actions[position].name = core_str_from_cstr(k_rows[position].action);
        g_actions[position].summary = core_str_from_cstr(k_rows[position].summary);
        g_actions[position].tool = core_str_from_cstr(k_rows[position].name);
    }
    g_family = (mcp_family_t){core_str_from_cstr("books"), core_str_from_cstr("Bank books"),
                              core_str_from_cstr(k_summary), g_actions, TOOLS};
    g_set = (mcp_toolset_t){booktool_toolset.tools, booktool_toolset.n_tools, btfx_ctx()};
    g_server = (mcp_server_t){core_str_from_cstr("club"), core_str_from_cstr("1.0.0"), core_str_from_cstr(""), &g_set,
                              1, NULL, NULL, &g_family, 1};
}

static bool post(const char *body, mcp_out_t *out) {
    mcp_in_t in = {core_str_from_cstr("2025-11-25"), {NULL, 0}, {NULL, 0}, core_str_from_cstr(body)};
    core_buf_t text;
    if (!core_arena_init(&g_arena, g_arena_memory, sizeof g_arena_memory)) return false;
    if (!core_buf_init(&text, g_text_memory, sizeof g_text_memory)) return false;
    if (!core_buf_init(&g_body, g_body_memory, sizeof g_body_memory)) return false;
    return mcp_handle(&g_server, &in, &g_arena, &text, &g_body, out);
}

static bool body_holds(const char *needle) {
    return strstr(core_buf_cstr(&g_body), needle) != NULL;
}

static void t_the_merged_family_schema_lists_and_runs(ctest_t *test) {
    mcp_out_t out = {0, false};
    CHECK(test, btfx_open(btfx_local("2026-12-01", 10, 0)));
    build_family();
    CHECK(test, post(k_list, &out));
    CHECK_EQ_U64(test, out.status, 200);
    CHECK(test, body_holds("\"name\":\"books\""));
    CHECK(test, body_holds("set_account, submit_statement, submit_lines, lines, suggest, apply_suggestions: An "
                           "account's label or id"));
    CHECK(test, body_holds("- submit_lines (submit_bank_lines): Record up to 50 lines of a statement (for the reader). "
                        "Arguments: account, statement_id (required), lines (required)."));
    CHECK(test, body_holds("- void (void_bank_entry): Take a duplicated or wrong line or statement out of the books."));
    CHECK(test, body_holds("- match (match_money): Explain money by invoices, requests or a reason; must balance."));
    CHECK(test, post(k_call, &out));
    CHECK_EQ_U64(test, out.status, 200);
    CHECK(test, body_holds("Accounts: 0."));
}

static void t_bind_needs_a_context_an_environment_and_a_caller(ctest_t *test) {
    static booktool_ctx_t ctx;
    club_env_t env;
    memset(&env, 0, sizeof env);
    CHECK(test, !booktool_toolset.bind(NULL, &env));
    CHECK(test, !booktool_toolset.bind(&ctx, NULL));
    CHECK(test, !booktool_toolset.bind(&ctx, &env));
    CHECK(test, btfx_open(btfx_local("2026-12-01", 10, 0)));
    CHECK(test, btfx_ctx()->invoice_requests.status != NULL);
}

static void t_a_missing_bank_book_is_not_available_to_every_tool(ctest_t *test) {
    size_t position;
    CHECK(test, btfx_open(btfx_local("2026-12-01", 10, 0)));
    CHECK(test, btfx_bind_without(BANKBOOK_SLICE));
    for (position = 0; position < TOOLS; position++) {
        CHECK_EQ_STR(test, btfx_error(k_rows[position].name, "{\"bogus\":1}"), "the bank books are not available.\n");
    }
    CHECK(test, btfx_rebind());
    CHECK_EQ_STR(test, btfx_ok("list_bank_accounts", "{}"), "Accounts: 0.\n");
    CHECK_EQ_U64(test, btfx_submits(), 0);
}

static void t_a_tool_without_an_answer_buffer_fails(ctest_t *test) {
    bool is_error = false;
    size_t position;
    CHECK(test, btfx_open(btfx_local("2026-12-01", 10, 0)));
    for (position = 0; position < TOOLS; position++) {
        CHECK(test, !booktool_toolset.tools[position].call(btfx_ctx(), NULL, NULL, &is_error));
        CHECK(test, !booktool_toolset.tools[position].call(NULL, NULL, NULL, NULL));
    }
}

CTEST_SUITE("booktool_table",
            {"the_toolset_is_books_with_ten_tools_in_contract_order",
             t_the_toolset_is_books_with_ten_tools_in_contract_order},
            {"the_matching_actions_share_their_sub_schemas", t_the_matching_actions_share_their_sub_schemas},
            {"every_schema_is_a_closed_object_without_action", t_every_schema_is_a_closed_object_without_action},
            {"shared_properties_have_one_sub_schema", t_shared_properties_have_one_sub_schema},
            {"the_merged_family_schema_lists_and_runs", t_the_merged_family_schema_lists_and_runs},
            {"bind_needs_a_context_an_environment_and_a_caller", t_bind_needs_a_context_an_environment_and_a_caller},
            {"a_missing_bank_book_is_not_available_to_every_tool",
             t_a_missing_bank_book_is_not_available_to_every_tool},
            {"a_tool_without_an_answer_buffer_fails", t_a_tool_without_an_answer_buffer_fails})
