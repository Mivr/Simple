#include "systems/club/calendar/caltool/caltool.h"

#include "systems/club/calendar/caltool/src/caltool_impl.h"

static const char upcoming_name[] = "list_upcoming_events";
static const char upcoming_title[] = "List upcoming events";
static const char upcoming_description[] =
    "Lists the club's upcoming published events, soonest first: events that have not ended yet. Each event has "
    "name, start_utc, end_utc, brand (the organizer), kind (none, party, social or education), sold_out and, "
    "when known, url. All times are UTC in ISO 8601 form, for example 2026-12-05T20:00:00Z. The result also "
    "holds now_utc, the time the list was made for, and count.";
static const char upcoming_input_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"limit\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":50,\"default\":20,"
    "\"description\":\"Most events to return.\"},"
    "\"brand\":{\"type\":\"string\","
    "\"description\":\"Only events of this brand, as organizer or co-organizer; case does not matter.\"}},"
    "\"additionalProperties\":false}";

static const char find_name[] = "find_events";
static const char find_title[] = "Find events";
static const char find_description[] =
    "Finds the club's events on one night or on a range of nights, past or future, and gives each event's id for "
    "the tools that take event_id. Give date for one night, or from_date and to_date for a range of at most 62 "
    "nights; brand and series_id narrow the list. A night is the local date the evening starts: an event that "
    "starts at 01:00 belongs to the night before. Each line holds the night, the start and end in local club time, "
    "the name, the series with its id, the status and the id. Lists events of every status, including cancelled "
    "ones. Shows at most 100 events per call; when there are more, the last line says how many were not shown and "
    "the offset that shows them. Read-only: it changes nothing.";
static const char find_input_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"date\":{\"type\":\"string\",\"description\":\"One night, YYYY-MM-DD: the local date the evening starts.\"},"
    "\"from_date\":{\"type\":\"string\",\"description\":\"First night of a range, YYYY-MM-DD. Use with to_date.\"},"
    "\"to_date\":{\"type\":\"string\","
    "\"description\":\"Last night of the range, YYYY-MM-DD, included. At most 62 nights in all.\"},"
    "\"brand\":{\"type\":\"string\","
    "\"description\":\"Only events of this brand, as organizer or co-organizer; case does not matter.\"},"
    "\"series_id\":{\"type\":\"string\",\"description\":\"Only events of this series: its id as list_series "
    "shows it, or its name (case does not matter).\"},"
    "\"offset\":{\"type\":\"integer\",\"minimum\":0,\"default\":0,"
    "\"description\":\"Events to skip, as the last line of a longer answer says.\"}},"
    "\"additionalProperties\":false}";

static const char series_name[] = "list_series";
static const char series_title[] = "List event series";
static const char series_description[] =
    "Lists the club's event series (a series is a recurring party, such as a monthly night), ordered by name, each "
    "with its id and the number of its upcoming published events (events that have not ended yet). Takes no "
    "arguments. Use a series id or name as the series_id argument of find_events. Read-only: it changes nothing.";
static const char series_input_schema[] = "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}";

static bool bound_upcoming_events(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    const caltool_bound_t *b = ctx;
    caltool_ctx_t wave1 = {NULL, 0};
    if (b != NULL && b->call != NULL) {
        wave1.cal = b->cal;
        wave1.now_utc = b->call->now_utc;
    }
    return caltool_list_upcoming_events(&wave1, args, text, is_error);
}

static bool caltool_bind(void *ctx, const club_env_t *env) {
    caltool_bound_t *b = ctx;
    const cal_slice_t *cal;
    if (b == NULL || env == NULL || env->call == NULL) return false;
    cal = club_slice(env, CLUB_SLICE_CALENDAR);
    if (cal == NULL) return false;
    b->cal = cal;
    b->call = env->call;
    return true;
}

const mcp_tool_t caltool_tools[] = {
    {
        .name = {upcoming_name, sizeof upcoming_name - 1u},
        .title = {upcoming_title, sizeof upcoming_title - 1u},
        .description = {upcoming_description, sizeof upcoming_description - 1u},
        .input_schema = {upcoming_input_schema, sizeof upcoming_input_schema - 1u},
        .call = caltool_list_upcoming_events,
        .flags = MCP_TOOL_READ_ONLY,
    },
};

const size_t caltool_n_tools = sizeof(caltool_tools) / sizeof(caltool_tools[0]);

static const mcp_tool_t toolset_tools[] = {
    {
        .name = {upcoming_name, sizeof upcoming_name - 1u},
        .title = {upcoming_title, sizeof upcoming_title - 1u},
        .description = {upcoming_description, sizeof upcoming_description - 1u},
        .input_schema = {upcoming_input_schema, sizeof upcoming_input_schema - 1u},
        .call = bound_upcoming_events,
        .flags = MCP_TOOL_READ_ONLY,
    },
    {
        .name = {find_name, sizeof find_name - 1u},
        .title = {find_title, sizeof find_title - 1u},
        .description = {find_description, sizeof find_description - 1u},
        .input_schema = {find_input_schema, sizeof find_input_schema - 1u},
        .call = caltool_find_events,
        .flags = MCP_TOOL_READ_ONLY,
    },
    {
        .name = {series_name, sizeof series_name - 1u},
        .title = {series_title, sizeof series_title - 1u},
        .description = {series_description, sizeof series_description - 1u},
        .input_schema = {series_input_schema, sizeof series_input_schema - 1u},
        .call = caltool_list_series,
        .flags = MCP_TOOL_READ_ONLY,
    },
};

const club_toolset_t caltool_toolset = {
    "caltool", toolset_tools, sizeof toolset_tools / sizeof toolset_tools[0], sizeof(caltool_bound_t), caltool_bind,
};
