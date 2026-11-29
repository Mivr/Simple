#include <string.h>

#include "systems/club/staff/shifttool/src/shifttool_impl.h"

_Static_assert(SHIFTTOOL_RANGE_NIGHTS == 31 && SHIFTTOOL_DEFAULT_NIGHTS == 7, "list_shifts says 31 nights and 6 more");
_Static_assert(SHIFTS_LINES_CAP == 12 && SHIFTS_DEFAULT_SHIFTS_CAP == 12, "set_default_shifts says 12 and 12");
_Static_assert(SHIFTS_NOTE_BYTES == 52 && SHIFTS_NAME_BYTES == 24, "the schemas say 52 and 24 bytes");
_Static_assert(SHIFTS_POSITIONS_CAP == 32 && SHIFTS_PAY_MAX_CENTS == 1000000, "the schemas say 32 and 1000000");
_Static_assert(SHIFTS_OFFSET_MAX_MIN == 1440 && SHIFTTOOL_SLOT_MAX == 255, "the schemas say 1440 and 255");

static const char list_description[] =
    "Lists the staff shifts of club events, one block per event: night date, local start and end, event name, series "
    "name and id and event id, then one line per shift with position and slot number, local times, the person or "
    "OPEN, pay and note. Give event_id, or date (one night), or from_date and to_date (at most 31 nights), or person "
    "(an id or email: alone it lists that person's upcoming shifts, with date or from_date and to_date their shifts "
    "in those nights). With no arguments it lists tonight and the next 6 nights. Times are the club's local time. A "
    "long answer stops after a whole block and its last line gives the offset that continues it. Changes nothing.";

static const char list_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"event_id\":{\"type\":\"string\",\"description\":\"Event id (UUID) from list_shifts.\"},"
    "\"date\":{\"type\":\"string\",\"description\":\"Night as YYYY-MM-DD, the local date the night starts.\"},"
    "\"from_date\":{\"type\":\"string\",\"description\":\"First night YYYY-MM-DD.\"},"
    "\"to_date\":{\"type\":\"string\",\"description\":\"Last night YYYY-MM-DD, at most 30 nights after from_date.\"},"
    "\"person\":{\"type\":[\"integer\",\"string\"],\"description\":\"Person id (the number after #) or email.\"},"
    "\"offset\":{\"type\":\"integer\",\"minimum\":0,"
    "\"description\":\"Events (or shifts) to skip; the last line of a cut answer gives it.\"}},"
    "\"additionalProperties\":false}";

static const char my_description[] =
    "Lists the upcoming shifts of the person calling, soonest first: night date, local times, position and slot, "
    "event name and id, pay and note. A shift that overlaps another of yours is marked \"overlaps\". Takes only "
    "offset, which the last line of a cut answer gives. Changes nothing.";

static const char my_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"offset\":{\"type\":\"integer\",\"minimum\":0,"
    "\"description\":\"Shifts to skip; the last line of a cut answer gives it.\"}},"
    "\"additionalProperties\":false}";

static const char assign_description[] =
    "Puts a person on one shift of one event. Give event_id (or date when that night has one event), position, "
    "person (id or email) and optionally slot (the number after the position in list_shifts; default: the first OPEN "
    "one). Optional start_time and end_time (local HH:MM), pay_cents and note change this shift only. Refused when "
    "another person is on the shift or the person already has a shift on this event. A person on another event at "
    "overlapping times is allowed; the answer lists the overlap. Immediate; no outside system is involved.";

static const char assign_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"event_id\":{\"type\":\"string\",\"description\":\"Event id (UUID) from list_shifts.\"},"
    "\"date\":{\"type\":\"string\",\"description\":\"Night as YYYY-MM-DD, the local date the night starts.\"},"
    "\"position\":{\"type\":\"string\",\"description\":\"Position name from list_positions; case does not matter.\"},"
    "\"slot\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":255,"
    "\"description\":\"Number after the position in list_shifts.\"},"
    "\"person\":{\"type\":[\"integer\",\"string\"],\"description\":\"Person id (the number after #) or email.\"},"
    "\"start_time\":{\"type\":\"string\",\"description\":\"Local time HH:MM; before 12:00 means the next morning.\"},"
    "\"end_time\":{\"type\":\"string\",\"description\":\"Local time HH:MM; before 12:00 means the next morning.\"},"
    "\"pay_cents\":{\"type\":[\"integer\",\"null\"],\"minimum\":0,\"maximum\":1000000,"
    "\"description\":\"Pay for this shift in euro cents; null for none.\"},"
    "\"note\":{\"type\":\"string\",\"description\":\"Short note, at most 52 bytes; empty clears it.\"}},"
    "\"required\":[\"position\",\"person\"],\"additionalProperties\":false}";

static const char unassign_description[] =
    "Takes a person off one shift of one event; the shift stays, OPEN. Give event_id (or date) and either person, or "
    "position and slot. Immediate; no outside system is involved.";

static const char unassign_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"event_id\":{\"type\":\"string\",\"description\":\"Event id (UUID) from list_shifts.\"},"
    "\"date\":{\"type\":\"string\",\"description\":\"Night as YYYY-MM-DD, the local date the night starts.\"},"
    "\"person\":{\"type\":[\"integer\",\"string\"],\"description\":\"Person id (the number after #) or email.\"},"
    "\"position\":{\"type\":\"string\",\"description\":\"Position name from list_positions; case does not matter.\"},"
    "\"slot\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":255,"
    "\"description\":\"Number after the position in list_shifts.\"}},"
    "\"additionalProperties\":false}";

static const char add_description[] =
    "Adds one shift to one event only, beyond its series defaults. Give event_id (or date) and position; optionally "
    "person, start_time and end_time (local HH:MM; default: the times of that position in the series defaults, else "
    "the event's own times), pay_cents and note. The shift gets the next slot number of its position. To change "
    "every event of a series use set_default_shifts. Immediate; no outside system is involved.";

static const char add_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"event_id\":{\"type\":\"string\",\"description\":\"Event id (UUID) from list_shifts.\"},"
    "\"date\":{\"type\":\"string\",\"description\":\"Night as YYYY-MM-DD, the local date the night starts.\"},"
    "\"position\":{\"type\":\"string\",\"description\":\"Position name from list_positions; case does not matter.\"},"
    "\"person\":{\"type\":[\"integer\",\"string\"],\"description\":\"Person id (the number after #) or email.\"},"
    "\"start_time\":{\"type\":\"string\",\"description\":\"Local time HH:MM; before 12:00 means the next morning.\"},"
    "\"end_time\":{\"type\":\"string\",\"description\":\"Local time HH:MM; before 12:00 means the next morning.\"},"
    "\"pay_cents\":{\"type\":[\"integer\",\"null\"],\"minimum\":0,\"maximum\":1000000,"
    "\"description\":\"Pay for this shift in euro cents; null for none.\"},"
    "\"note\":{\"type\":\"string\",\"description\":\"Short note, at most 52 bytes; empty clears it.\"}},"
    "\"required\":[\"position\"],\"additionalProperties\":false}";

static const char remove_description[] =
    "Removes one shift from one event only; the series defaults stay as they are. Give event_id (or date), position "
    "and optionally slot (default: the highest-numbered OPEN one). Refused while a person is on it: unassign first. "
    "Immediate; no outside system is involved.";

static const char remove_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"event_id\":{\"type\":\"string\",\"description\":\"Event id (UUID) from list_shifts.\"},"
    "\"date\":{\"type\":\"string\",\"description\":\"Night as YYYY-MM-DD, the local date the night starts.\"},"
    "\"position\":{\"type\":\"string\",\"description\":\"Position name from list_positions; case does not matter.\"},"
    "\"slot\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":255,"
    "\"description\":\"Number after the position in list_shifts.\"}},"
    "\"required\":[\"position\"],\"additionalProperties\":false}";

static const char list_defaults_description[] =
    "Lists the default shifts of event series: per series its name and id, then lines of position, head count, "
    "start (minutes from the event start; negative is before) and end (minutes from the event end; positive is "
    "after), with the position's default pay. Give series_id, or event_id or date to see that event's series; with "
    "no arguments it lists every series that has defaults. A long answer stops after a whole series and its last "
    "line gives the offset that continues it. Changes nothing.";

static const char list_defaults_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"series_id\":{\"type\":\"string\",\"description\":\"Series id (UUID) as list_shifts or the calendar shows it.\"},"
    "\"event_id\":{\"type\":\"string\",\"description\":\"Event id (UUID) from list_shifts.\"},"
    "\"date\":{\"type\":\"string\",\"description\":\"Night as YYYY-MM-DD, the local date the night starts.\"},"
    "\"offset\":{\"type\":\"integer\",\"minimum\":0,"
    "\"description\":\"Series to skip; the last line of a cut answer gives it.\"}},"
    "\"additionalProperties\":false}";

static const char set_defaults_description[] =
    "Replaces the whole default set of one series. Give series_id (or event_id or date to use that event's series) "
    "and shifts: a list of {position, count, start_offset_min, end_offset_min}, start_offset_min in minutes from the "
    "event start and end_offset_min in minutes from the event end (negative is before). An empty list clears the "
    "set. At most 12 lines and 12 shifts. Events that have not started follow the new set at once and keep every "
    "person already on a shift; events that have started keep the shifts they had. Immediate; no outside system is "
    "involved.";

static const char set_defaults_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"series_id\":{\"type\":\"string\",\"description\":\"Series id (UUID) as list_shifts or the calendar shows it.\"},"
    "\"event_id\":{\"type\":\"string\",\"description\":\"Event id (UUID) from list_shifts.\"},"
    "\"date\":{\"type\":\"string\",\"description\":\"Night as YYYY-MM-DD, the local date the night starts.\"},"
    "\"shifts\":{\"type\":\"array\",\"maxItems\":12,\"items\":{\"type\":\"object\",\"properties\":{"
    "\"position\":{\"type\":\"string\"},"
    "\"count\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":12,\"default\":1},"
    "\"start_offset_min\":{\"type\":\"integer\",\"minimum\":-1440,\"maximum\":1440,\"default\":0},"
    "\"end_offset_min\":{\"type\":\"integer\",\"minimum\":-1440,\"maximum\":1440,\"default\":0}},"
    "\"required\":[\"position\"],\"additionalProperties\":false},\"description\":\"The whole new set, in order.\"}},"
    "\"required\":[\"shifts\"],\"additionalProperties\":false}";

static const char positions_description[] =
    "Lists the staff positions: id, name and default pay per shift in euro. Changes nothing.";

static const char positions_schema[] = "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}";

static const char set_position_description[] =
    "Adds a staff position, or changes one. Give name and optionally pay_cents (default pay per shift in euro cents; "
    "null for none): a new name adds a position, a known name changes its pay. Give id to rename that position or "
    "change its pay. At most 32 positions; a name is 1 to 24 bytes. A new default pay reaches the shifts of events "
    "that have not started and have no pay of their own. Immediate; no outside system is involved.";

static const char set_position_schema[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":32,\"description\":\"Position id from list_positions.\"},"
    "\"name\":{\"type\":\"string\",\"description\":\"Position name, 1 to 24 bytes, for example barman.\"},"
    "\"pay_cents\":{\"type\":[\"integer\",\"null\"],\"minimum\":0,\"maximum\":1000000,"
    "\"description\":\"Default pay per shift in euro cents; null for none.\"}},"
    "\"additionalProperties\":false}";

static const mcp_tool_t shifttool_tools[] = {
    {{"list_shifts", 11}, {"List shifts", 11}, {list_description, sizeof list_description - 1u},
     {list_schema, sizeof list_schema - 1u}, shifttool_list_shifts, MCP_TOOL_READ_ONLY},
    {{"my_shifts", 9}, {"List my shifts", 14}, {my_description, sizeof my_description - 1u},
     {my_schema, sizeof my_schema - 1u}, shifttool_my_shifts, MCP_TOOL_READ_ONLY},
    {{"assign_shift", 12}, {"Assign a shift", 14}, {assign_description, sizeof assign_description - 1u},
     {assign_schema, sizeof assign_schema - 1u}, shifttool_assign_shift, MCP_TOOL_IDEMPOTENT},
    {{"unassign_shift", 14}, {"Unassign a shift", 16}, {unassign_description, sizeof unassign_description - 1u},
     {unassign_schema, sizeof unassign_schema - 1u}, shifttool_unassign_shift,
     MCP_TOOL_DESTRUCTIVE | MCP_TOOL_IDEMPOTENT},
    {{"add_shift", 9}, {"Add a shift", 11}, {add_description, sizeof add_description - 1u},
     {add_schema, sizeof add_schema - 1u}, shifttool_add_shift, 0},
    {{"remove_shift", 12}, {"Remove a shift", 14}, {remove_description, sizeof remove_description - 1u},
     {remove_schema, sizeof remove_schema - 1u}, shifttool_remove_shift, MCP_TOOL_DESTRUCTIVE},
    {{"list_default_shifts", 19}, {"List default shifts", 19},
     {list_defaults_description, sizeof list_defaults_description - 1u},
     {list_defaults_schema, sizeof list_defaults_schema - 1u}, shifttool_list_default_shifts, MCP_TOOL_READ_ONLY},
    {{"set_default_shifts", 18}, {"Set default shifts", 18},
     {set_defaults_description, sizeof set_defaults_description - 1u},
     {set_defaults_schema, sizeof set_defaults_schema - 1u}, shifttool_set_default_shifts,
     MCP_TOOL_DESTRUCTIVE | MCP_TOOL_IDEMPOTENT},
    {{"list_positions", 14}, {"List positions", 14}, {positions_description, sizeof positions_description - 1u},
     {positions_schema, sizeof positions_schema - 1u}, shifttool_list_positions, MCP_TOOL_READ_ONLY},
    {{"set_position", 12}, {"Add or change a position", 24},
     {set_position_description, sizeof set_position_description - 1u},
     {set_position_schema, sizeof set_position_schema - 1u}, shifttool_set_position, MCP_TOOL_IDEMPOTENT},
};

static bool shifttool_bind(void *ctx, const club_env_t *env) {
    shifttool_ctx_t *bound = ctx;
    if (bound == NULL || env == NULL) return false;
    memset(bound, 0, sizeof *bound);
    bound->env = *env;
    return true;
}

const club_toolset_t shifttool_toolset = {
    "shifttool", shifttool_tools, sizeof shifttool_tools / sizeof shifttool_tools[0], sizeof(shifttool_ctx_t),
    shifttool_bind,
};
