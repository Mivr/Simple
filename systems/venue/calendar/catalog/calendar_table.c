#include "systems/venue/calendar/catalog/calendar_catalog.h"

static const declare_tool calendar_rows[] = {
    {.name = "list_upcoming_events",
     .title = "List upcoming events",
     .description = "Lists the club's upcoming published events, soonest first: events that have not ended yet. Each even"
                  "t has name, start_utc, end_utc, brand (the organizer), kind (none, party, social or education), sold"
                  "_out and, when known, url. All times are UTC in ISO 8601 form, for example 2026-12-05T20:00:00Z. The"
                  " result also holds now_utc, the time the list was made for, and count.",
     .schema = "{\"type\":\"object\",\"properties\":{\"limit\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":50,\"default\":20,\"desc"
                  "ription\":\"Most events to return.\"},\"brand\":{\"type\":\"string\",\"description\":\"Only events of this brand"
                  ", as organizer or co-organizer; case does not matter.\"}},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "find_events",
     .title = "Find events",
     .description = "Finds the club's events on one night or on a range of nights, past or future, and gives each event's"
                  " id for the tools that take event_id. Give date for one night, or from_date and to_date for a range "
                  "of at most 62 nights; brand and series_id narrow the list. A night is the local date the evening sta"
                  "rts: an event that starts at 01:00 belongs to the night before. Each line holds the night, the start"
                  " and end in local club time, the name, the series with its id, the status and the id. Lists events o"
                  "f every status, including cancelled ones. Shows at most 100 events per call; when there are more, th"
                  "e last line says how many were not shown and the offset that shows them. Read-only: it changes nothi"
                  "ng.",
     .schema = "{\"type\":\"object\",\"properties\":{\"date\":{\"type\":\"string\",\"description\":\"One night, YYYY-MM-DD: the loc"
                  "al date the evening starts.\"},\"from_date\":{\"type\":\"string\",\"description\":\"First night of a range, YY"
                  "YY-MM-DD. Use with to_date.\"},\"to_date\":{\"type\":\"string\",\"description\":\"Last night of the range, YYY"
                  "Y-MM-DD, included. At most 62 nights in all.\"},\"brand\":{\"type\":\"string\",\"description\":\"Only events o"
                  "f this brand, as organizer or co-organizer; case does not matter.\"},\"series_id\":{\"type\":\"string\",\"de"
                  "scription\":\"Only events of this series: its id as list_series shows it, or its name (case does not m"
                  "atter).\"},\"offset\":{\"type\":\"integer\",\"minimum\":0,\"default\":0,\"description\":\"Events to skip, as the l"
                  "ast line of a longer answer says.\"}},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "list_series",
     .title = "List event series",
     .description = "Lists the club's event series (a series is a recurring party, such as a monthly night), ordered by n"
                  "ame, each with its id and the number of its upcoming published events (events that have not ended ye"
                  "t). Takes no arguments. Use a series id or name as the series_id argument of find_events. Read-only:"
                  " it changes nothing.",
     .schema = "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
};

const declare_table calendar_table = {
    .tools = calendar_rows,
    .tool_count = sizeof calendar_rows / sizeof calendar_rows[0],
};
