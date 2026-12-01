#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/books/closetool/tests/ctfx.h"

enum { TOOLS = 11, ARENA_BYTES = 1048576, TEXT_BYTES = 65536, BODY_BYTES = 262144, WRITE_CAP = 4096 };

typedef struct {
    const char *name;
    const char *title;
    uint8_t flags;
    const char *action;
    const char *summary;
} tool_row_t;

static const tool_row_t k_rows[TOOLS] = {
    {"get_month_status", "Show the month-end checklist", MCP_TOOL_READ_ONLY, "status",
     "The month-end checklist of a month, with what is still open."},
    {"confirm_month_item", "Confirm or waive a month-end step", MCP_TOOL_IDEMPOTENT, "confirm",
     "Confirm, waive or withdraw a step of the checklist."},
    {"list_fiscal_devices", "List fiscal devices", MCP_TOOL_READ_ONLY, "devices",
     "Fiscal devices with the reports held per month."},
    {"set_fiscal_device", "Add or change a fiscal device", 0, "set_device", "Add a fiscal device or change one."},
    {"submit_fiscal_report", "Submit a fiscal device's monthly report", MCP_TOOL_IDEMPOTENT, "submit_fiscal_report",
     "Record a monthly report of a fiscal device."},
    {"get_fiscal_month", "Compare fiscal reports with receipts", MCP_TOOL_READ_ONLY, "fiscal",
     "Fiscal reports of a month against the receipts."},
    {"set_supplier_class", "Set a supplier's expense class", MCP_TOOL_IDEMPOTENT, "set_supplier_class",
     "Set the expense class of a supplier."},
    {"get_month_pnl", "Show the month's profit and loss", MCP_TOOL_READ_ONLY, "pnl", "The month's profit and loss."},
    {"export_month", "Export the accountant's package", MCP_TOOL_READ_ONLY, "export",
     "One part of a closed month's package as CSV."},
    {"close_month", "Close a month", 0, "close", "Close a month whose steps are done."},
    {"reopen_month", "Reopen a closed month", MCP_TOOL_DESTRUCTIVE, "reopen", "Reopen a closed month."},
};

static const char *const k_descriptions[TOOLS] = {
    "Shows the month-end checklist of one month (default: the previous month): each step (statements, fiscal report"
    "s, invoices read, bank lines matched, cash, shifts, paper invoices scanned, undocumented expenses reviewed, pa"
    "ckage sent) with done, waived, open or not yet due, the first gaps with the ids to act on and the tool to use,"
    " the target day of each step, and whether the month can be closed now. A closed month also shows who closed it"
    " and whether its figures changed since. Reads only.",
    "Records a person's word on one step of a month: confirm paper_invoices_scanned, undocumented_reviewed or packa"
    "ge_sent (the last only after closing); waive a computed step (statements, fiscal, invoices, bank_matched, cash"
    ", shifts) with a note of at most 48 bytes, for the whole step or, for statements and fiscal, one account or de"
    "vice (and for a device, one report kind); or withdraw an earlier confirmation or waiver (mark withdraw). Refus"
    "ed for a closed month except package_sent. The change is immediate and lives only in this system.",
    "Lists the fiscal devices (cash registers) with their vendor, the register each serves (door, bar, other), whet"
    "her this system mirrors their receipts (pos, with the POS register number) or not (none), serial and fiscal me"
    "mory number, the days each was in use, and for the last three months which of its two monthly reports are held"
    " and from where (printed, or summed from its Z reports). Reads only.",
    "Adds a fiscal device or changes one: give label, vendor (datecs, daisy or other), register (door, bar or other"
    "), mirror (pos when its receipts reach this system through the POS, with pos_register; none otherwise), serial"
    ", fiscal_memory and from_date to add; give device and any of label, pos_register, from_date and to_date to cha"
    "nge. Serial, fiscal memory number, vendor, mirror and register cannot change: a replaced or moved device is ad"
    "ded as a new record from the first of a month, with to_date set on the old one. The change is immediate and li"
    "ves only in this system.",
    "Records the figures of one monthly report of one fiscal device: kind payments (figures cash, card, other, tota"
    "l, storno) or vat (figures group_a, group_b, group_v, group_g, each group's rate as printed, and the total vat"
    "); source printed (a report the device printed: give file_id, the invoices file record of the scan, unless it "
    "was read from the device journal) or zsum (the sum of the month's daily Z reports of a device this system does"
    " not mirror, from the journal month summary); the first and last Z numbers and how many Z reports. The papers "
    "reader submits what it read with review naming the figures to check; a person submits with checked true after "
    "comparing with the paper, and the reader can then no longer overwrite them. The answer compares the figures wi"
    "th the receipts this system mirrors, or with the device's own Z sum. Refused for a closed month. The change is"
    " immediate.",
    "For one month, per register (door, bar, other): the figures of each device's two reports as entered and where "
    "they came from; for devices whose receipts this system mirrors, the same figures computed from those receipts "
    "for the calendar month (fiscal days end at midnight, not at the end of the bar night) and the difference of ea"
    "ch; for devices it does not mirror, the sum of their Z reports, a printed report against it, and any gap in th"
    "e Z numbers; and the figures waiting for a person's check. The VAT split from receipts assumes the tip line is"
    " the only group A item. Reads only.",
    "Sets the expense class of a supplier, by EIK, for the profit and loss: stock, rent, utilities, security, servi"
    "ces, marketing, equipment, fees or other; none removes it. Applies to all its invoices, past and future, close"
    "d months included: their profit and loss and a package built again show the new class (the answer lists the cl"
    "osed months affected). The change is immediate and lives only in this system.",
    "Computes the profit and loss of one month. view accounting (default) shows what the documents support: sales n"
    "et of VAT from the fiscal reports (or from the receipts where a report is missing, labelled so), tips apart, p"
    "urchases from invoices by supplier class (by tax event date; fee invoices apart), fees, salaries, contribution"
    "s and other taxes from explained bank and cash money, and the result; VAT paid or refunded is shown below the "
    "result, not in it. view real also subtracts the undocumented expenses (money explained as undocumented: shift "
    "pay, purchases without invoice, other) and shows shift pay owed by the shifts against shift pay paid. view bot"
    "h shows the two side by side. The month need not be closed; an open month's figures can change. Reads only; th"
    "e real view is never exported.",
    "For the pack program: returns one part of the accountant's package of a closed month as CSV (UTF-8, ';' separa"
    "ted, decimal point, dates YYYY-MM-DD, one header row): manifest (text), files (which source files to copy and "
    "the name each gets), bank_lines, fiscal, purchases or cash. Long parts come in pages; call again with offset. "
    "Only documented records are exported: undocumented expenses and the real profit and loss never are; the cash p"
    "art ends with one line for the month's cash without documents as a net amount. Staff schedules and hours come "
    "from labour.export. Reads only.",
    "Closes a month once every step is done or waived and it is the 8th of the next month or later: stores the mont"
    "h's figures, after which bank statements, lines, matches and fiscal reports of that month are refused until it"
    " is reopened. Refused with the open steps listed when the month is not ready. Then build the package with the "
    "pack program. The change is immediate.",
    "Reopens a closed month so that its books can be changed; give the reason (at most 56 bytes). "
    "The package already sent becomes out of date: close the month again and send the new package. "
    "The change is immediate.",
};

static const char k_month_schema[] =
    "{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"description\":\"A month as YYYY-MM. Default: the "
    "previous month (devices: the last three months); required by export, close and reopen.\"}";
static const char k_device_schema[] =
    "{\"type\":\"string\",\"minLength\":1,\"maxLength\":16,\"description\":\"A fiscal device's label or id, as "
    "devices shows them.\"}";
static const char k_kind_schema[] =
    "{\"type\":\"string\",\"enum\":[\"payments\",\"vat\"],\"description\":\"A fiscal report kind: payments (by "
    "payment type) or vat (by VAT group).\"}";
static const char k_list[] = "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\",\"params\":{}}";
static const char k_call[] =
    "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/call\",\"params\":{\"name\":\"monthend\",\"arguments\":"
    "{\"action\":\"devices\"}}}";
static const size_t k_month_tools[] = {0, 1, 2, 4, 5, 7, 8, 9, 10};
static const size_t k_device_tools[] = {1, 3, 4};
static const size_t k_kind_tools[] = {1, 4};

static _Alignas(64) unsigned char g_arena_memory[ARENA_BYTES];
static char g_text_memory[TEXT_BYTES];
static char g_body_memory[BODY_BYTES];
static char g_written[WRITE_CAP];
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
        if (json_parse(&g_arena, closetool_toolset.tools[position].input_schema, NULL, &g_schemas[position], NULL) !=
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
    if (!core_buf_init(&written, g_written, WRITE_CAP) || !json_write(&written, property(tool, name))) return false;
    return strcmp(core_buf_cstr(&written), expected) == 0;
}

static int64_t max_length(size_t tool, const char *name) {
    int64_t length = -1;
    return json_get_i64(json_obj_get(property(tool, name), core_str_from_cstr("maxLength")), &length) ? length : -1;
}

static void t_the_toolset_is_monthend_with_eleven_tools_in_contract_order(ctest_t *test) {
    size_t position;
    CHECK(test, strcmp(closetool_toolset.name, "monthend") == 0);
    CHECK_EQ_U64(test, closetool_toolset.n_tools, TOOLS);
    CHECK_EQ_U64(test, closetool_toolset.ctx_bytes, sizeof(closetool_ctx_t));
    for (position = 0; position < TOOLS && position < closetool_toolset.n_tools; position++) {
        const mcp_tool_t *tool = &closetool_toolset.tools[position];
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
    size_t position;
    CHECK(test, parse_schemas());
    for (position = 0; position < sizeof k_month_tools / sizeof k_month_tools[0]; position++) {
        CHECK(test, property_is(k_month_tools[position], "month", k_month_schema));
    }
    for (position = 0; position < sizeof k_device_tools / sizeof k_device_tools[0]; position++) {
        CHECK(test, property_is(k_device_tools[position], "device", k_device_schema));
    }
    for (position = 0; position < sizeof k_kind_tools / sizeof k_kind_tools[0]; position++) {
        CHECK(test, property_is(k_kind_tools[position], "kind", k_kind_schema));
    }
    CHECK(test, property(3, "month") == NULL);
    CHECK(test, property(6, "month") == NULL);
}

static void t_note_and_reason_keep_their_own_limits(ctest_t *test) {
    CHECK(test, parse_schemas());
    CHECK_EQ_I64(test, max_length(1, "note"), 48);
    CHECK_EQ_I64(test, max_length(10, "reason"), 56);
    CHECK(test, property(1, "reason") == NULL);
    CHECK(test, property(10, "note") == NULL);
    CHECK(test, property(1, "mark") != NULL);
    CHECK(test, property(4, "figures") != NULL);
}

static void build_family(void) {
    size_t position;
    for (position = 0; position < TOOLS; position++) {
        g_actions[position].name = core_str_from_cstr(k_rows[position].action);
        g_actions[position].summary = core_str_from_cstr(k_rows[position].summary);
        g_actions[position].tool = core_str_from_cstr(k_rows[position].name);
    }
    g_family = (mcp_family_t){core_str_from_cstr("monthend"), core_str_from_cstr("Month end"),
                              core_str_from_cstr("The month-end checklist, fiscal reports and the package."),
                              g_actions, TOOLS};
    g_set = (mcp_toolset_t){closetool_toolset.tools, closetool_toolset.n_tools, ctfx_ctx()};
    g_server = (mcp_server_t){core_str_from_cstr("club"), core_str_from_cstr("1.0.0"), core_str_from_cstr(""), &g_set,
                              1, NULL, NULL, &g_family, 1};
}

static bool post(const char *body, mcp_out_t *out) {
    mcp_in_t request = {core_str_from_cstr("2025-11-25"), {NULL, 0}, {NULL, 0}, core_str_from_cstr(body)};
    core_buf_t text;
    if (!core_arena_init(&g_arena, g_arena_memory, sizeof g_arena_memory)) return false;
    if (!core_buf_init(&text, g_text_memory, sizeof g_text_memory)) return false;
    if (!core_buf_init(&g_body, g_body_memory, sizeof g_body_memory)) return false;
    return mcp_handle(&g_server, &request, &g_arena, &text, &g_body, out);
}

static bool body_holds(const char *needle) {
    return strstr(core_buf_cstr(&g_body), needle) != NULL;
}

static void t_the_merged_family_schema_lists_and_runs(ctest_t *test) {
    mcp_out_t out = {0, false};
    CHECK(test, ctfx_open(ctfx_local("2026-12-06", 10, 0)));
    build_family();
    CHECK(test, post(k_list, &out));
    CHECK_EQ_U64(test, out.status, 200);
    CHECK(test, body_holds("\"name\":\"monthend\""));
    CHECK(test, body_holds("- reopen (reopen_month): Reopen a closed month."));
    CHECK(test, body_holds("- close (close_month): Close a month whose steps are done. Arguments: month (required)."));
    CHECK(test, post(k_call, &out));
    CHECK_EQ_U64(test, out.status, 200);
    CHECK(test, body_holds("Devices: 0."));
}

static void t_bind_needs_a_context_an_environment_and_a_caller(ctest_t *test) {
    static closetool_ctx_t ctx;
    club_env_t env;
    memset(&env, 0, sizeof env);
    CHECK(test, !closetool_toolset.bind(NULL, &env));
    CHECK(test, !closetool_toolset.bind(&ctx, NULL));
    CHECK(test, !closetool_toolset.bind(&ctx, &env));
    CHECK(test, ctfx_open(ctfx_local("2026-12-06", 10, 0)));
    CHECK(test, ctfx_ctx()->invoice_requests.status != NULL);
}

static void t_a_missing_month_end_store_is_not_available_to_every_tool(ctest_t *test) {
    size_t position;
    CHECK(test, ctfx_open(ctfx_local("2026-12-06", 10, 0)));
    CHECK(test, ctfx_bind_without(MONTHEND_SLICE));
    for (position = 0; position < TOOLS; position++) {
        CHECK_EQ_STR(test, ctfx_error(k_rows[position].name, "{\"bogus\":1}"),
                     "the month-end tools are not available.\n");
    }
    CHECK(test, ctfx_rebind());
    CHECK_EQ_STR(test, ctfx_ok("list_fiscal_devices", "{}"), "Devices: 0.\n");
    CHECK_EQ_U64(test, ctfx_submits(), 0);
}

static void t_a_tool_without_an_answer_buffer_fails(ctest_t *test) {
    bool is_error = false;
    size_t position;
    CHECK(test, ctfx_open(ctfx_local("2026-12-06", 10, 0)));
    for (position = 0; position < TOOLS; position++) {
        CHECK(test, !closetool_toolset.tools[position].call(ctfx_ctx(), NULL, NULL, &is_error));
        CHECK(test, !closetool_toolset.tools[position].call(NULL, NULL, NULL, NULL));
    }
}

CTEST_SUITE("closetool_table",
            {"the_toolset_is_monthend_with_eleven_tools_in_contract_order",
             t_the_toolset_is_monthend_with_eleven_tools_in_contract_order},
            {"every_schema_is_a_closed_object_without_action", t_every_schema_is_a_closed_object_without_action},
            {"shared_properties_have_one_sub_schema", t_shared_properties_have_one_sub_schema},
            {"note_and_reason_keep_their_own_limits", t_note_and_reason_keep_their_own_limits},
            {"the_merged_family_schema_lists_and_runs", t_the_merged_family_schema_lists_and_runs},
            {"bind_needs_a_context_an_environment_and_a_caller", t_bind_needs_a_context_an_environment_and_a_caller},
            {"a_missing_month_end_store_is_not_available_to_every_tool",
             t_a_missing_month_end_store_is_not_available_to_every_tool},
            {"a_tool_without_an_answer_buffer_fails", t_a_tool_without_an_answer_buffer_fails})
