#include <string.h>

#include "systems/club/staff/labourtool/src/labourtool_internal.h"

_Static_assert(LABOURTOOL_OFFSET_MAX == CONTRACTS_ROWS_CAP, "the offset schema and its error say 8192");
_Static_assert(LABOURTOOL_CONTRACT_MAX == CONTRACTS_CAP, "the contract schema and its error say 64");
_Static_assert(LABOURTOOL_COVERAGE_NIGHTS_MAX == 31, "the to_date error says 31 nights");
_Static_assert(LABOURTOOL_REPORT_MONTHS_MAX == 4, "the to_month error says four months");

static const char contracts_description[] =
    "Lists the labour contracts and the owner's own record: person, kind (part_time, full_time, owner, civil), daily "
    "hours, summarised working time and its reference period, start and end, the Employment Register entry day, the n"
    "ight-work medical check, and which shift positions count as bar or door staff. Reads only.";

static const char contracts_schema[] =
    "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}";

static const char set_contract_description[] =
    "Records a person's labour contract as signed, or the owner's own record: person, kind (part_time, full_time, own"
    "er, civil), daily_hours (part-time: for example 4), start_date, and optionally end_date, reference_months (summa"
    "rised working time, 1 to 4) with period_start (YYYY-MM), break_minutes (deducted from shifts over 6 hours), regi"
    "ster_date (the Employment Register entry), medical_date (night work check), night_worker and position (the shift"
    " position it is for). Give contract to change one; the person cannot change. Two employment or owner records of "
    "one person cannot overlap. This records what was signed; it does not file anything. The change is immediate.";

static const char set_contract_schema[] =
    "{\"type\":\"object\",\"properties\":{\"contract\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":64,\"descripti"
    "on\":\"The contract to change; omit to add one.\"},\"person\":{\"type\":[\"integer\",\"string\"],\"description\""
    ":\"Person id (the number after #) or email.\"},\"kind\":{\"type\":\"string\",\"enum\":[\"part_time\",\"full_time"
    "\",\"owner\",\"civil\"],\"description\":\"The kind of record.\"},\"daily_hours\":{\"type\":\"number\",\"minimum"
    "\":1,\"maximum\":8,\"description\":\"Contract hours a day in quarter hours: 1 to 7.75 part_time, 8 full_time; om"
    "it for owner and civil.\"},\"start_date\":{\"type\":\"string\",\"minLength\":10,\"maxLength\":10,\"description\""
    ":\"YYYY-MM-DD: the first day of the contract.\"},\"end_date\":{\"type\":\"string\",\"maxLength\":10,\"descriptio"
    "n\":\"YYYY-MM-DD: the last day; \\\"\\\" while open.\"},\"reference_months\":{\"type\":\"integer\",\"minimum\":0"
    ",\"maximum\":4,\"description\":\"Summarised working time: reference period in months, 1 to 4; 0 none (default)."
    "\"},\"period_start\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"description\":\"YYYY-MM: the month t"
    "he first reference period starts; with reference_months.\"},\"break_minutes\":{\"type\":\"integer\",\"minimum\":"
    "0,\"maximum\":60,\"description\":\"Break deducted from a shift over 6 hours; default 0.\"},\"register_date\":{\""
    "type\":\"string\",\"maxLength\":10,\"description\":\"YYYY-MM-DD: the Employment Register entry; \\\"\\\" not yet"
    ".\"},\"medical_date\":{\"type\":\"string\",\"maxLength\":10,\"description\":\"YYYY-MM-DD: the last night-work me"
    "dical check; \\\"\\\" none.\"},\"night_worker\":{\"type\":\"boolean\",\"description\":\"true when the person is "
    "a night worker; default false.\"},\"position\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":24,\"descripti"
    "on\":\"Position name from shifts list_positions; case does not matter.\"}},\"additionalProperties\":false}";

static const char set_role_description[] =
    "Sets whether shifts of a staff position count as bar staff, door staff or neither for the staffing of a night. T"
    "he change is immediate.";

static const char set_role_schema[] =
    "{\"type\":\"object\",\"properties\":{\"position\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":24,\"descri"
    "ption\":\"Position name from shifts list_positions; case does not matter.\"},\"role\":{\"type\":\"string\",\"enu"
    "m\":[\"bar\",\"door\",\"none\"],\"description\":\"bar, door or none.\"}},\"required\":[\"position\",\"role\"],\""
    "additionalProperties\":false}";

static const char report_description[] =
    "For a month (default the current one) or a range of at most four months (month to to_month), and optionally one "
    "person: per declared person and week, each shift with start, end, worked hours, night hours and converted hours "
    "(marked planned, not confirmed, when nobody fixed its times), the rest before it, and the week's totals; per ref"
    "erence period the norm, the hours worked and the difference (idle time or excess); every labour finding with the"
    " rule it breaks; the schedule approval of each month; and, apart, the shifts by people without a labour contract"
    " (not declared), which the staffing rule does not count. Built only from the recorded shifts. Reads only.";

static const char report_schema[] =
    "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"descriptio"
    "n\":\"A month as YYYY-MM. Default the current month (report); required by approve_schedule and export.\"},\"to_m"
    "onth\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"description\":\"YYYY-MM: the last month of a range"
    " from month, at most four months.\"},\"person\":{\"type\":[\"integer\",\"string\"],\"description\":\"Person id ("
    "the number after #) or email.\"},\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":8192,\"description\""
    ":\"Lines, nights or rows to skip; the last line of a cut answer gives it.\"}},\"additionalProperties\":false}";

static const char coverage_description[] =
    "For one night (date) or a range of at most 31 nights: the bar and door turnover and receipts per hour, the decla"
    "red staff on shift per hour (people with a labour contract, and the owner), the people on shift without a contra"
    "ct shown apart and not counted, and the staffing rule: at least one declared person in every hour with receipts,"
    " one declared person per 45 receipts in an hour, and at most 300.00 EUR of bar turnover per declared staff-hour."
    " Nights that fail are listed first, with the hour and rule. Reads only.";

static const char coverage_schema[] =
    "{\"type\":\"object\",\"properties\":{\"date\":{\"type\":\"string\",\"minLength\":10,\"maxLength\":10,\"descripti"
    "on\":\"YYYY-MM-DD: one night (the day it starts).\"},\"from_date\":{\"type\":\"string\",\"minLength\":10,\"maxLe"
    "ngth\":10,\"description\":\"YYYY-MM-DD: the first night of a range.\"},\"to_date\":{\"type\":\"string\",\"minLen"
    "gth\":10,\"maxLength\":10,\"description\":\"YYYY-MM-DD: the last night of the range, at most 31 nights.\"},\"off"
    "set\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":8192,\"description\":\"Lines, nights or rows to skip; the "
    "last line of a cut answer gives it.\"}},\"additionalProperties\":false}";

static const char approve_description[] =
    "Approves the named schedule of a month as the shifts of declared people now stand (normally before the month sta"
    "rts, as summarised working time requires), keeping those rows as approved, with who approved it and when, so the"
    " approved schedule can be shown later and later changes show. Refused while the planned shifts break a blocking "
    "rule (shift length, rest, weekly hours, the norm, contract days, medical check, register entry); the answer list"
    "s them. Show the schedule to the staff after approving. The change is immediate.";

static const char approve_schema[] =
    "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"descriptio"
    "n\":\"A month as YYYY-MM. Default the current month (report); required by approve_schedule and export.\"}},\"req"
    "uired\":[\"month\"],\"additionalProperties\":false}";

static const char export_description[] =
    "For the accountant's package and for an inspection: the named schedule as it was approved (part schedule) or the"
    " worked hours from the recorded shifts (part hours) of a month for declared people only, as CSV (UTF-8, ';' sepa"
    "rated, dates YYYY-MM-DD). Hours include night hours and converted hours per person and the reference-period tota"
    "ls; a shift whose times nobody confirmed is marked planned. People without a labour contract are not in it: it i"
    "s the record of the employment contracts. Reads only.";

static const char export_schema[] =
    "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"descriptio"
    "n\":\"A month as YYYY-MM. Default the current month (report); required by approve_schedule and export.\"},\"part"
    "\":{\"type\":\"string\",\"enum\":[\"schedule\",\"hours\"],\"description\":\"schedule (as approved) or hours (fro"
    "m the recorded shifts).\"},\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":8192,\"description\":\"Lin"
    "es, nights or rows to skip; the last line of a cut answer gives it.\"}},\"required\":[\"month\",\"part\"],\"addi"
    "tionalProperties\":false}";

static const mcp_tool_t labourtool_tools[] = {
    {{"list_contracts", 14}, {"List labour contracts", 21}, {contracts_description, sizeof contracts_description - 1u},
     {contracts_schema, sizeof contracts_schema - 1u}, labourtool_contracts_tool, MCP_TOOL_READ_ONLY},
    {{"set_contract", 12}, {"Add or change a labour contract", 31},
     {set_contract_description, sizeof set_contract_description - 1u},
     {set_contract_schema, sizeof set_contract_schema - 1u}, labourtool_set_contract_tool, 0},
    {{"set_role", 8}, {"Count a shift position as bar or door staff", 43},
     {set_role_description, sizeof set_role_description - 1u}, {set_role_schema, sizeof set_role_schema - 1u},
     labourtool_set_role_tool, MCP_TOOL_IDEMPOTENT},
    {{"get_labour_report", 17}, {"Show the labour report", 22}, {report_description, sizeof report_description - 1u},
     {report_schema, sizeof report_schema - 1u}, labourtool_report_tool, MCP_TOOL_READ_ONLY},
    {{"get_staff_coverage", 18}, {"Compare staffing with turnover", 30},
     {coverage_description, sizeof coverage_description - 1u}, {coverage_schema, sizeof coverage_schema - 1u},
     labourtool_coverage_tool, MCP_TOOL_READ_ONLY},
    {{"approve_schedule", 16}, {"Approve a month's schedule", 26},
     {approve_description, sizeof approve_description - 1u}, {approve_schema, sizeof approve_schema - 1u},
     labourtool_approve_tool, 0},
    {{"export_schedule", 15}, {"Export the schedule and hours", 29},
     {export_description, sizeof export_description - 1u}, {export_schema, sizeof export_schema - 1u},
     labourtool_export_tool, MCP_TOOL_READ_ONLY},
};

static bool labourtool_bind(void *ctx, const club_env_t *env) {
    labourtool_ctx_t *bound = ctx;
    if (bound == NULL) return false;
    memset(bound, 0, sizeof *bound);
    if (env == NULL || env->call == NULL) return false;
    bound->env = *env;
    return true;
}

const club_toolset_t labourtool_toolset = {
    .name = "labour",
    .tools = labourtool_tools,
    .n_tools = sizeof labourtool_tools / sizeof labourtool_tools[0],
    .ctx_bytes = sizeof(labourtool_ctx_t),
    .bind = labourtool_bind,
};
