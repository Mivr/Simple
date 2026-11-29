#include <string.h>

#include "systems/club/money/moneytool/src/moneytool_impl.h"

_Static_assert(MONEYTOOL_RANGE_MAX_NIGHTS == 62, "the list_income description and schema say 62 and 61");
_Static_assert(MONEYTOOL_EURO_MAX == 1000000, "the set_night_forecast schema says 1000000");
_Static_assert((int64_t)MONEYTOOL_EURO_MAX * 100 == FORECAST_MAX_CENTS, "the tool limit is the forecast limit");
_Static_assert(MONEYTOOL_EVENTS_PER_NIGHT >= MONEYTOOL_NAMES_PER_LINE, "every named event was fetched");

static const char get_description[] =
    "Shows the income of one night at the club. Give either date (YYYY-MM-DD, the local date the night starts; a "
    "night runs from noon to noon local time) or event_id (the UUID of a calendar event; its night is the one its "
    "start falls in). The answer says whether the night is final (all its receipts taken in) or still running, and "
    "gives the calendar event(s) of the night, income split bar / door / other, payments split cash / card / other, "
    "tips, receipt counts, and the forecast with the difference to expected in euro and percent. All amounts are "
    "euro, gross (VAT included), from the receipts of the point-of-sale system (POS) or, for nights before it, from "
    "imported night totals (bar and door only). Income does not include tips. Tips are tips recorded at the bar's "
    "POS; tips given on the card terminal's own prompt are not included. Times are local time. Reads only; changes "
    "nothing.";

static const char get_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"date\":{\"type\":\"string\",\"description\":\"The night as YYYY-MM-DD, the local date it starts.\"},"
    "\"event_id\":{\"type\":\"string\",\"description\":\"UUID of a calendar event; its night is used.\"}},"
    "\"additionalProperties\":false}";

static const char list_description[] =
    "Lists income night by night for a range of nights, with a totals line. Give from_date and to_date (YYYY-MM-DD, "
    "the local dates the nights start, both included, at most 62 nights). Lists only nights that have income, a "
    "forecast or a calendar event. Each line gives the night's state (final, not final, not started, or imported for "
    "nights before the point-of-sale system), income split bar / door / other, payments cash / card / other, tips, "
    "receipts and voids, the forecast with the difference to expected, and the event names. All amounts are euro, "
    "gross (VAT included). Income does not include tips. Tips are tips recorded at the bar's POS; tips given on the "
    "card terminal's own prompt are not included. A long answer stops after a whole night and its last line gives "
    "the offset that continues it. Reads only; changes nothing.";

static const char list_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"from_date\":{\"type\":\"string\",\"description\":\"First night, YYYY-MM-DD.\"},"
    "\"to_date\":{\"type\":\"string\",\"description\":\"Last night, YYYY-MM-DD, at most 61 days after from_date.\"},"
    "\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":62,"
    "\"description\":\"Listed nights to skip; the last line of a cut answer gives it.\"}},"
    "\"required\":[\"from_date\",\"to_date\"],\"additionalProperties\":false}";

static const char set_description[] =
    "Sets the forecast for one night by hand: expected income, optionally low and high, optionally the expected bar "
    "and door parts. Give date (YYYY-MM-DD, the local date the night starts) and amounts in euro, gross (VAT "
    "included), with at most two decimals; low must not be above expected, high not below it, and bar plus door not "
    "above it. The forecast replaces any earlier forecast of that night, imported or by hand; the earlier one is not "
    "kept for display. It is refused when the stored forecast was made later than this call. The change is "
    "immediate and lives only in this system; nothing is sent to an outside system. It does not change income.";

static const char set_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"date\":{\"type\":\"string\",\"description\":\"The night as YYYY-MM-DD, the local date it starts.\"},"
    "\"expected\":{\"type\":\"number\",\"minimum\":0,\"maximum\":1000000,"
    "\"description\":\"Expected income in euro, gross.\"},"
    "\"low\":{\"type\":\"number\",\"minimum\":0,\"maximum\":1000000,\"description\":\"Low end of the forecast in euro.\"},"
    "\"high\":{\"type\":\"number\",\"minimum\":0,\"maximum\":1000000,"
    "\"description\":\"High end of the forecast in euro.\"},"
    "\"bar\":{\"type\":\"number\",\"minimum\":0,\"maximum\":1000000,\"description\":\"Expected bar income in euro.\"},"
    "\"door\":{\"type\":\"number\",\"minimum\":0,\"maximum\":1000000,\"description\":\"Expected door income in euro.\"}},"
    "\"required\":[\"date\",\"expected\"],\"additionalProperties\":false}";

static const mcp_tool_t moneytool_tools[] = {
    {{"get_night_income", 16}, {"Get one night's income", 22}, {get_description, sizeof get_description - 1u},
     {get_schema, sizeof get_schema - 1u}, moneytool_get_night_income, MCP_TOOL_READ_ONLY},
    {{"list_income", 11}, {"List income by night", 20}, {list_description, sizeof list_description - 1u},
     {list_schema, sizeof list_schema - 1u}, moneytool_list_income, MCP_TOOL_READ_ONLY},
    {{"set_night_forecast", 18}, {"Set a night's forecast", 22}, {set_description, sizeof set_description - 1u},
     {set_schema, sizeof set_schema - 1u}, moneytool_set_night_forecast, MCP_TOOL_IDEMPOTENT},
};

static bool moneytool_bind(void *ctx, const club_env_t *env) {
    moneytool_ctx_t *bound = ctx;
    moneytool_ctx_t filled;
    if (bound == NULL) return false;
    memset(bound, 0, sizeof *bound);
    if (env == NULL || env->call == NULL) return false;
    filled.sales = club_slice(env, SALES_SLICE);
    filled.forecast = club_slice(env, FORECAST_SLICE);
    filled.cal = club_slice(env, CLUB_SLICE_CALENDAR);
    filled.env = *env;
    if (filled.sales == NULL || filled.forecast == NULL || filled.cal == NULL) return false;
    *bound = filled;
    return true;
}

const club_toolset_t moneytool_toolset = {
    "money", moneytool_tools, sizeof moneytool_tools / sizeof moneytool_tools[0], sizeof(moneytool_ctx_t),
    moneytool_bind,
};
