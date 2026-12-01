#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/staff/labourtool/tests/ltfx.h"

enum { TOOLS = 7, ARENA_BYTES = 1048576, TEXT_BYTES = 65536, BODY_BYTES = 131072, WRITE_CAP = 4096 };

typedef struct {
    const char *name;
    const char *title;
    uint8_t flags;
    const char *action;
    const char *summary;
} tool_row_t;

static const tool_row_t k_rows[TOOLS] = {
    {"list_contracts", "List labour contracts", MCP_TOOL_READ_ONLY, "contracts",
     "Labour contracts, the owner's record and which positions count as bar or door staff."},
    {"set_contract", "Add or change a labour contract", 0, "set_contract",
     "Record a labour contract as signed, or change one."},
    {"set_role", "Count a shift position as bar or door staff", MCP_TOOL_IDEMPOTENT, "set_role",
     "Count a shift position as bar staff, door staff or neither."},
    {"get_labour_report", "Show the labour report", MCP_TOOL_READ_ONLY, "report",
     "Hours per declared person and week, reference periods and labour findings."},
    {"get_staff_coverage", "Compare staffing with turnover", MCP_TOOL_READ_ONLY, "coverage",
     "Declared staff per hour against receipts and turnover, night by night."},
    {"approve_schedule", "Approve a month's schedule", 0, "approve_schedule",
     "Approve a month's named schedule as the shifts now stand."},
    {"export_schedule", "Export the schedule and hours", MCP_TOOL_READ_ONLY, "export",
     "The approved schedule or the worked hours of a month, as CSV (for the package)."},
};

static const char *const k_descriptions[TOOLS] = {
    "Lists the labour contracts and the owner's own record: person, kind (part_time, full_time, owner, civil), daily "
    "hours, summarised working time and its reference period, start and end, the Employment Register entry day, the n"
    "ight-work medical check, and which shift positions count as bar or door staff. Reads only.",
    "Records a person's labour contract as signed, or the owner's own record: person, kind (part_time, full_time, own"
    "er, civil), daily_hours (part-time: for example 4), start_date, and optionally end_date, reference_months (summa"
    "rised working time, 1 to 4) with period_start (YYYY-MM), break_minutes (deducted from shifts over 6 hours), regi"
    "ster_date (the Employment Register entry), medical_date (night work check), night_worker and position (the shift"
    " position it is for). Give contract to change one; the person cannot change. Two employment or owner records of "
    "one person cannot overlap. This records what was signed; it does not file anything. The change is immediate.",
    "Sets whether shifts of a staff position count as bar staff, door staff or neither for the staffing of a night. T"
    "he change is immediate.",
    "For a month (default the current one) or a range of at most four months (month to to_month), and optionally one "
    "person: per declared person and week, each shift with start, end, worked hours, night hours and converted hours "
    "(marked planned, not confirmed, when nobody fixed its times), the rest before it, and the week's totals; per ref"
    "erence period the norm, the hours worked and the difference (idle time or excess); every labour finding with the"
    " rule it breaks; the schedule approval of each month; and, apart, the shifts by people without a labour contract"
    " (not declared), which the staffing rule does not count. Built only from the recorded shifts. Reads only.",
    "For one night (date) or a range of at most 31 nights: the bar and door turnover and receipts per hour, the decla"
    "red staff on shift per hour (people with a labour contract, and the owner), the people on shift without a contra"
    "ct shown apart and not counted, and the staffing rule: at least one declared person in every hour with receipts,"
    " one declared person per 45 receipts in an hour, and at most 300.00 EUR of bar turnover per declared staff-hour."
    " Nights that fail are listed first, with the hour and rule. Reads only.",
    "Approves the named schedule of a month as the shifts of declared people now stand (normally before the month sta"
    "rts, as summarised working time requires), keeping those rows as approved, with who approved it and when, so the"
    " approved schedule can be shown later and later changes show. Refused while the planned shifts break a blocking "
    "rule (shift length, rest, weekly hours, the norm, contract days, medical check, register entry); the answer list"
    "s them. Show the schedule to the staff after approving. The change is immediate.",
    "For the accountant's package and for an inspection: the named schedule as it was approved (part schedule) or the"
    " worked hours from the recorded shifts (part hours) of a month for declared people only, as CSV (UTF-8, ';' sepa"
    "rated, dates YYYY-MM-DD). Hours include night hours and converted hours per person and the reference-period tota"
    "ls; a shift whose times nobody confirmed is marked planned. People without a labour contract are not in it: it i"
    "s the record of the employment contracts. Reads only."};

static const char k_person_schema[] =
    "{\"type\":[\"integer\",\"string\"],\"description\":\"Person id (the number after #) or email.\"}";
static const char k_position_schema[] =
    "{\"type\":\"string\",\"minLength\":1,\"maxLength\":24,\"description\":\"Position name from shifts list_positions"
    "; case does not matter.\"}";
static const char k_month_schema[] =
    "{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"description\":\"A month as YYYY-MM. Default the current m"
    "onth (report); required by approve_schedule and export.\"}";
static const char k_offset_schema[] =
    "{\"type\":\"integer\",\"minimum\":0,\"maximum\":8192,\"description\":\"Lines, nights or rows to skip; the last l"
    "ine of a cut answer gives it.\"}";
static const char k_summary[] =
    "Labour records from the recorded shifts: contracts, hours per declared person and week, staffing against turnove"
    "r, the approved schedule and its export. Changes are immediate; shifts are never changed here.";
static const char k_list[] = "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\",\"params\":{}}";
static const char k_call[] =
    "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/call\",\"params\":{\"name\":\"labour\",\"arguments\":"
    "{\"action\":\"contracts\"}}}";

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
        if (json_parse(&g_arena, labourtool_toolset.tools[position].input_schema, NULL, &g_schemas[position], NULL) !=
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

static void t_the_toolset_is_labour_with_seven_tools_in_contract_order(ctest_t *test) {
    size_t position;
    CHECK(test, strcmp(labourtool_toolset.name, "labour") == 0);
    CHECK_EQ_U64(test, labourtool_toolset.n_tools, TOOLS);
    CHECK_EQ_U64(test, labourtool_toolset.ctx_bytes, sizeof(labourtool_ctx_t));
    for (position = 0; position < TOOLS && position < labourtool_toolset.n_tools; position++) {
        const mcp_tool_t *tool = &labourtool_toolset.tools[position];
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
    CHECK(test, property_is(1, "person", k_person_schema));
    CHECK(test, property_is(3, "person", k_person_schema));
    CHECK(test, property_is(1, "position", k_position_schema));
    CHECK(test, property_is(2, "position", k_position_schema));
    CHECK(test, property_is(3, "month", k_month_schema));
    CHECK(test, property_is(5, "month", k_month_schema));
    CHECK(test, property_is(6, "month", k_month_schema));
    CHECK(test, property_is(3, "offset", k_offset_schema));
    CHECK(test, property_is(4, "offset", k_offset_schema));
    CHECK(test, property_is(6, "offset", k_offset_schema));
}

static void build_family(void) {
    size_t position;
    for (position = 0; position < TOOLS; position++) {
        g_actions[position].name = core_str_from_cstr(k_rows[position].action);
        g_actions[position].summary = core_str_from_cstr(k_rows[position].summary);
        g_actions[position].tool = core_str_from_cstr(k_rows[position].name);
    }
    g_family = (mcp_family_t){core_str_from_cstr("labour"), core_str_from_cstr("Labour records"),
                              core_str_from_cstr(k_summary), g_actions, TOOLS};
    g_set = (mcp_toolset_t){labourtool_toolset.tools, labourtool_toolset.n_tools, ltfx_ctx()};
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
    CHECK(test, ltfx_open(ltfx_local("2026-12-01", 10, 0)));
    build_family();
    CHECK(test, post(k_list, &out));
    CHECK_EQ_U64(test, out.status, 200);
    CHECK(test, body_holds("\"name\":\"labour\""));
    CHECK(test, body_holds("set_contract, report: Person id (the number after #) or email."));
    CHECK(test, body_holds("- approve_schedule (approve_schedule): Approve a month's named schedule as the shifts now "
                           "stand. Arguments: month (required)."));
    CHECK(test, post(k_call, &out));
    CHECK_EQ_U64(test, out.status, 200);
    CHECK(test, body_holds("Contracts: 0."));
}

static void t_bind_needs_a_context_an_environment_and_a_caller(ctest_t *test) {
    static labourtool_ctx_t ctx;
    club_env_t env;
    memset(&env, 0, sizeof env);
    CHECK(test, !labourtool_toolset.bind(NULL, &env));
    CHECK(test, !labourtool_toolset.bind(&ctx, NULL));
    CHECK(test, !labourtool_toolset.bind(&ctx, &env));
    CHECK(test, ltfx_open(ltfx_local("2026-12-01", 10, 0)));
}

static void t_a_missing_slice_makes_every_tool_unavailable(ctest_t *test) {
    static const uint8_t needed[] = {CONTRACTS_SLICE, SHIFTS_SLICE, CLUB_SLICE_PEOPLE};
    size_t slice, position;
    CHECK(test, ltfx_open(ltfx_local("2026-12-01", 10, 0)));
    for (slice = 0; slice < sizeof needed; slice++) {
        CHECK(test, ltfx_bind_without(needed[slice]));
        for (position = 0; position < TOOLS; position++) {
            CHECK_EQ_STR(test, ltfx_error(k_rows[position].name, "{\"bogus\":1}"),
                         "the labour tools are not available.\n");
        }
    }
    CHECK(test, ltfx_rebind());
    CHECK_EQ_STR(test, ltfx_ok("list_contracts", "{}"),
                 "Contracts: 0.\nPositions: bar none; door none; others not counted.\n");
    CHECK_EQ_U64(test, ltfx_submits(), 0);
}

static void t_a_tool_without_an_answer_buffer_fails(ctest_t *test) {
    bool is_error = false;
    size_t position;
    CHECK(test, ltfx_open(ltfx_local("2026-12-01", 10, 0)));
    for (position = 0; position < TOOLS; position++) {
        CHECK(test, !labourtool_toolset.tools[position].call(ltfx_ctx(), NULL, NULL, &is_error));
        CHECK(test, !labourtool_toolset.tools[position].call(NULL, NULL, NULL, NULL));
    }
}

static void t_an_unbound_context_is_not_available(ctest_t *test) {
    static labourtool_ctx_t unbound;
    static char memory[256];
    core_buf_t text;
    bool is_error = false;
    CHECK(test, core_buf_init(&text, memory, sizeof memory));
    CHECK(test, labourtool_toolset.tools[0].call(&unbound, NULL, &text, &is_error));
    CHECK(test, is_error);
    CHECK_EQ_STR(test, core_buf_cstr(&text), "the labour tools are not available.\n");
}

CTEST_SUITE("labourtool_table",
            {"the_toolset_is_labour_with_seven_tools_in_contract_order",
             t_the_toolset_is_labour_with_seven_tools_in_contract_order},
            {"every_schema_is_a_closed_object_without_action", t_every_schema_is_a_closed_object_without_action},
            {"shared_properties_have_one_sub_schema", t_shared_properties_have_one_sub_schema},
            {"the_merged_family_schema_lists_and_runs", t_the_merged_family_schema_lists_and_runs},
            {"bind_needs_a_context_an_environment_and_a_caller", t_bind_needs_a_context_an_environment_and_a_caller},
            {"a_missing_slice_makes_every_tool_unavailable", t_a_missing_slice_makes_every_tool_unavailable},
            {"a_tool_without_an_answer_buffer_fails", t_a_tool_without_an_answer_buffer_fails},
            {"an_unbound_context_is_not_available", t_an_unbound_context_is_not_available})
