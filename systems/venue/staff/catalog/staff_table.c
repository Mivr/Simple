#include "systems/venue/staff/catalog/staff_tools.h"

const declare_tool staff_tool_rows[STAFF_TOOLS] = {
    {.name = "list_shifts",
     .title = "List shifts",
     .description = "Lists the staff shifts of club events, one block per event: night date, local start and end,"
                    " event name, series name and id and event id, then one line per shift with position and slot"
                    " number, local times, the person or OPEN, pay and note. Give event_id, or date (one night),"
                    " or from_date and to_date (at most 31 nights), or person (an id or email: alone it lists"
                    " that person's upcoming shifts, with date or from_date and to_date their shifts in those"
                    " nights). With no arguments it lists tonight and the next 6 nights. Times are the club's"
                    " local time. A long answer stops after a whole block and its last line gives the offset that"
                    " continues it. Changes nothing.",
     .schema = "{\"type\":\"object\",\"properties\":{\"event_id\":{\"type\":\"string\",\"description\":\"Event id (UUID)"
                    " from list_shifts.\"},\"date\":{\"type\":\"string\",\"description\":\"Night as YYYY-MM-DD, the local"
                    " date the night starts.\"},\"from_date\":{\"type\":\"string\",\"description\":\"First night"
                    " YYYY-MM-DD.\"},\"to_date\":{\"type\":\"string\",\"description\":\"Last night YYYY-MM-DD, at most 30"
                    " nights after from_date.\"},\"person\":{\"type\":[\"integer\",\"string\"],\"description\":\"Person id"
                    " (the number after #) or"
                    " email.\"},\"offset\":{\"type\":\"integer\",\"minimum\":0,\"description\":\"Events (or shifts) to skip;"
                    " the last line of a cut answer gives it.\"}},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "my_shifts",
     .title = "List my shifts",
     .description = "Lists the upcoming shifts of the person calling, soonest first: night date, local times,"
                    " position and slot, event name and id, pay and note. A shift that overlaps another of yours"
                    " is marked \"overlaps\". Takes only offset, which the last line of a cut answer gives. Changes"
                    " nothing.",
     .schema = "{\"type\":\"object\",\"properties\":{\"offset\":{\"type\":\"integer\",\"minimum\":0,\"description\":\"Shifts"
                    " to skip; the last line of a cut answer gives it.\"}},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "assign_shift",
     .title = "Assign a shift",
     .description = "Puts a person on one shift of one event. Give event_id (or date when that night has one"
                    " event), position, person (id or email) and optionally slot (the number after the position"
                    " in list_shifts; default: the first OPEN one). Optional start_time and end_time (local"
                    " HH:MM), pay_cents and note change this shift only. Refused when another person is on the"
                    " shift or the person already has a shift on this event. A person on another event at"
                    " overlapping times is allowed; the answer lists the overlap. Immediate; no outside system is"
                    " involved.",
     .schema = "{\"type\":\"object\",\"properties\":{\"event_id\":{\"type\":\"string\",\"description\":\"Event id (UUID)"
                    " from list_shifts.\"},\"date\":{\"type\":\"string\",\"description\":\"Night as YYYY-MM-DD, the local"
                    " date the night starts.\"},\"position\":{\"type\":\"string\",\"description\":\"Position name from"
                    " list_positions; case does not"
                    " matter.\"},\"slot\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":255,\"description\":\"Number after"
                    " the position in list_shifts.\"},\"person\":{\"type\":[\"integer\",\"string\"],\"description\":\"Person"
                    " id (the number after #) or email.\"},\"start_time\":{\"type\":\"string\",\"description\":\"Local time"
                    " HH:MM; before 12:00 means the next"
                    " morning.\"},\"end_time\":{\"type\":\"string\",\"description\":\"Local time HH:MM; before 12:00 means"
                    " the next"
                    " morning.\"},\"pay_cents\":{\"type\":[\"integer\",\"null\"],\"minimum\":0,\"maximum\":1000000,\"descriptio"
                    "n\":\"Pay for this shift in euro cents; null for"
                    " none.\"},\"note\":{\"type\":\"string\",\"description\":\"Short note, at most 52 bytes; empty clears"
                    " it.\"}},\"required\":[\"position\",\"person\"],\"additionalProperties\":false}",
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "unassign_shift",
     .title = "Unassign a shift",
     .description = "Takes a person off one shift of one event; the shift stays, OPEN. Give event_id (or date)"
                    " and either person, or position and slot. Immediate; no outside system is involved.",
     .schema = "{\"type\":\"object\",\"properties\":{\"event_id\":{\"type\":\"string\",\"description\":\"Event id (UUID)"
                    " from list_shifts.\"},\"date\":{\"type\":\"string\",\"description\":\"Night as YYYY-MM-DD, the local"
                    " date the night starts.\"},\"person\":{\"type\":[\"integer\",\"string\"],\"description\":\"Person id"
                    " (the number after #) or email.\"},\"position\":{\"type\":\"string\",\"description\":\"Position name"
                    " from list_positions; case does not"
                    " matter.\"},\"slot\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":255,\"description\":\"Number after"
                    " the position in list_shifts.\"}},\"additionalProperties\":false}",
     .annotations = DECLARE_DESTRUCTIVE | DECLARE_IDEMPOTENT},
    {.name = "add_shift",
     .title = "Add a shift",
     .description = "Adds one shift to one event only, beyond its series defaults. Give event_id (or date) and"
                    " position; optionally person, start_time and end_time (local HH:MM; default: the times of"
                    " that position in the series defaults, else the event's own times), pay_cents and note. The"
                    " shift gets the next slot number of its position. To change every event of a series use"
                    " set_default_shifts. Immediate; no outside system is involved.",
     .schema = "{\"type\":\"object\",\"properties\":{\"event_id\":{\"type\":\"string\",\"description\":\"Event id (UUID)"
                    " from list_shifts.\"},\"date\":{\"type\":\"string\",\"description\":\"Night as YYYY-MM-DD, the local"
                    " date the night starts.\"},\"position\":{\"type\":\"string\",\"description\":\"Position name from"
                    " list_positions; case does not"
                    " matter.\"},\"person\":{\"type\":[\"integer\",\"string\"],\"description\":\"Person id (the number after"
                    " #) or email.\"},\"start_time\":{\"type\":\"string\",\"description\":\"Local time HH:MM; before 12:00"
                    " means the next morning.\"},\"end_time\":{\"type\":\"string\",\"description\":\"Local time HH:MM;"
                    " before 12:00 means the next"
                    " morning.\"},\"pay_cents\":{\"type\":[\"integer\",\"null\"],\"minimum\":0,\"maximum\":1000000,\"descriptio"
                    "n\":\"Pay for this shift in euro cents; null for"
                    " none.\"},\"note\":{\"type\":\"string\",\"description\":\"Short note, at most 52 bytes; empty clears"
                    " it.\"}},\"required\":[\"position\"],\"additionalProperties\":false}",
     .annotations = 0},
    {.name = "remove_shift",
     .title = "Remove a shift",
     .description = "Removes one shift from one event only; the series defaults stay as they are. Give event_id"
                    " (or date), position and optionally slot (default: the highest-numbered OPEN one). Refused"
                    " while a person is on it: unassign first. Immediate; no outside system is involved.",
     .schema = "{\"type\":\"object\",\"properties\":{\"event_id\":{\"type\":\"string\",\"description\":\"Event id (UUID)"
                    " from list_shifts.\"},\"date\":{\"type\":\"string\",\"description\":\"Night as YYYY-MM-DD, the local"
                    " date the night starts.\"},\"position\":{\"type\":\"string\",\"description\":\"Position name from"
                    " list_positions; case does not"
                    " matter.\"},\"slot\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":255,\"description\":\"Number after"
                    " the position in list_shifts.\"}},\"required\":[\"position\"],\"additionalProperties\":false}",
     .annotations = DECLARE_DESTRUCTIVE},
    {.name = "list_default_shifts",
     .title = "List default shifts",
     .description = "Lists the default shifts of event series: per series its name and id, then lines of"
                    " position, head count, start (minutes from the event start; negative is before) and end"
                    " (minutes from the event end; positive is after), with the position's default pay. Give"
                    " series_id, or event_id or date to see that event's series; with no arguments it lists every"
                    " series that has defaults. A long answer stops after a whole series and its last line gives"
                    " the offset that continues it. Changes nothing.",
     .schema = "{\"type\":\"object\",\"properties\":{\"series_id\":{\"type\":\"string\",\"description\":\"Series id (UUID)"
                    " as list_shifts or the calendar shows it.\"},\"event_id\":{\"type\":\"string\",\"description\":\"Event"
                    " id (UUID) from list_shifts.\"},\"date\":{\"type\":\"string\",\"description\":\"Night as YYYY-MM-DD,"
                    " the local date the night"
                    " starts.\"},\"offset\":{\"type\":\"integer\",\"minimum\":0,\"description\":\"Series to skip; the last"
                    " line of a cut answer gives it.\"}},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "set_default_shifts",
     .title = "Set default shifts",
     .description = "Replaces the whole default set of one series. Give series_id (or event_id or date to use"
                    " that event's series) and shifts: a list of {position, count, start_offset_min,"
                    " end_offset_min}, start_offset_min in minutes from the event start and end_offset_min in"
                    " minutes from the event end (negative is before). An empty list clears the set. At most 12"
                    " lines and 12 shifts. Events that have not started follow the new set at once and keep every"
                    " person already on a shift; events that have started keep the shifts they had. Immediate; no"
                    " outside system is involved.",
     .schema = "{\"type\":\"object\",\"properties\":{\"series_id\":{\"type\":\"string\",\"description\":\"Series id (UUID)"
                    " as list_shifts or the calendar shows it.\"},\"event_id\":{\"type\":\"string\",\"description\":\"Event"
                    " id (UUID) from list_shifts.\"},\"date\":{\"type\":\"string\",\"description\":\"Night as YYYY-MM-DD,"
                    " the local date the night"
                    " starts.\"},\"shifts\":{\"type\":\"array\",\"maxItems\":12,\"items\":{\"type\":\"object\",\"properties\":{\"po"
                    "sition\":{\"type\":\"string\"},\"count\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":12,\"default\":1},\"s"
                    "tart_offset_min\":{\"type\":\"integer\",\"minimum\":-1440,\"maximum\":1440,\"default\":0},\"end_offset_m"
                    "in\":{\"type\":\"integer\",\"minimum\":-1440,\"maximum\":1440,\"default\":0}},\"required\":[\"position\"],\""
                    "additionalProperties\":false},\"description\":\"The whole new set, in"
                    " order.\"}},\"required\":[\"shifts\"],\"additionalProperties\":false}",
     .annotations = DECLARE_DESTRUCTIVE | DECLARE_IDEMPOTENT},
    {.name = "list_positions",
     .title = "List positions",
     .description = "Lists the staff positions: id, name and default pay per shift in euro. Changes nothing.",
     .schema = "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "set_position",
     .title = "Add or change a position",
     .description = "Adds a staff position, or changes one. Give name and optionally pay_cents (default pay per"
                    " shift in euro cents; null for none): a new name adds a position, a known name changes its"
                    " pay. Give id to rename that position or change its pay. At most 32 positions; a name is 1"
                    " to 24 bytes. A new default pay reaches the shifts of events that have not started and have"
                    " no pay of their own. Immediate; no outside system is involved.",
     .schema = "{\"type\":\"object\",\"properties\":{\"id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":32,\"description\""
                    ":\"Position id from list_positions.\"},\"name\":{\"type\":\"string\",\"description\":\"Position name, 1"
                    " to 24 bytes, for example"
                    " barman.\"},\"pay_cents\":{\"type\":[\"integer\",\"null\"],\"minimum\":0,\"maximum\":1000000,\"description"
                    "\":\"Default pay per shift in euro cents; null for none.\"}},\"additionalProperties\":false}",
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "list_contracts",
     .title = "List labour contracts",
     .description = "Lists the labour contracts and the owner's own record: person, kind (part_time, full_time,"
                    " owner, civil), daily hours, summarised working time and its reference period, start and"
                    " end, the Employment Register entry day, the night-work medical check, and which shift"
                    " positions count as bar or door staff. Reads only.",
     .schema = "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "set_contract",
     .title = "Add or change a labour contract",
     .description = "Records a person's labour contract as signed, or the owner's own record: person, kind"
                    " (part_time, full_time, owner, civil), daily_hours (part-time: for example 4), start_date,"
                    " and optionally end_date, reference_months (summarised working time, 1 to 4) with"
                    " period_start (YYYY-MM), break_minutes (deducted from shifts over 6 hours), register_date"
                    " (the Employment Register entry), medical_date (night work check), night_worker and position"
                    " (the shift position it is for). Give contract to change one; the person cannot change. Two"
                    " employment or owner records of one person cannot overlap. This records what was signed; it"
                    " does not file anything. The change is immediate.",
     .schema = "{\"type\":\"object\",\"properties\":{\"contract\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":64,\"descri"
                    "ption\":\"Omit to add one.\"},\"person\":{\"type\":[\"integer\",\"string\"],\"description\":\"Person id"
                    " (the number after #) or"
                    " email.\"},\"kind\":{\"type\":\"string\",\"enum\":[\"part_time\",\"full_time\",\"owner\",\"civil\"]},\"daily_h"
                    "ours\":{\"type\":\"number\",\"minimum\":1,\"maximum\":8,\"description\":\"Hours a day in quarters: below"
                    " 8 part_time, 8 full_time; omit for owner,"
                    " civil.\"},\"start_date\":{\"type\":\"string\",\"minLength\":10,\"maxLength\":10,\"description\":\"YYYY-MM"
                    "-DD: first day.\"},\"end_date\":{\"type\":\"string\",\"maxLength\":10,\"description\":\"YYYY-MM-DD: last"
                    " day; \\\"\\\" while"
                    " open.\"},\"reference_months\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":4,\"description\":\"Summari"
                    "sed working time period in months; 0 none"
                    " (default).\"},\"period_start\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"description\":\"YYY"
                    "Y-MM: start of the first period; with"
                    " reference_months.\"},\"break_minutes\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":60,\"description"
                    "\":\"Deducted from shifts over 6 hours; default"
                    " 0.\"},\"register_date\":{\"type\":\"string\",\"maxLength\":10,\"description\":\"YYYY-MM-DD: Employment"
                    " Register entry; \\\"\\\" not"
                    " yet.\"},\"medical_date\":{\"type\":\"string\",\"maxLength\":10,\"description\":\"YYYY-MM-DD: last"
                    " night-work medical check; \\\"\\\""
                    " none.\"},\"night_worker\":{\"type\":\"boolean\",\"description\":\"Default"
                    " false.\"},\"position\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":24,\"description\":\"Name from"
                    " shifts list_positions.\"}},\"additionalProperties\":false}",
     .annotations = 0},
    {.name = "set_role",
     .title = "Count a shift position as bar or door staff",
     .description = "Sets whether shifts of a staff position count as bar staff, door staff or neither for the"
                    " staffing of a night. The change is immediate.",
     .schema = "{\"type\":\"object\",\"properties\":{\"position\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":24,\"des"
                    "cription\":\"Name from shifts"
                    " list_positions.\"},\"role\":{\"type\":\"string\",\"enum\":[\"bar\",\"door\",\"none\"]}},\"required\":[\"posit"
                    "ion\",\"role\"],\"additionalProperties\":false}",
     .annotations = DECLARE_IDEMPOTENT},
    {.name = "get_labour_report",
     .title = "Show the labour report",
     .description = "For a month (default the current one) or a range of at most four months (month to to_month),"
                    " and optionally one person: per declared person and week, each shift with start, end, worked"
                    " hours, night hours and converted hours (marked planned, not confirmed, when nobody fixed"
                    " its times), the rest before it, and the week's totals; per reference period the norm, the"
                    " hours worked and the difference (idle time or excess); every labour finding with the rule"
                    " it breaks; the schedule approval of each month; and, apart, the shifts by people without a"
                    " labour contract (not declared), which the staffing rule does not count. Built only from the"
                    " recorded shifts. Reads only.",
     .schema = "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"descrip"
                    "tion\":\"YYYY-MM. Default: current month"
                    " (report).\"},\"to_month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"description\":\"YYYY-MM:"
                    " last month, at most four.\"},\"person\":{\"type\":[\"integer\",\"string\"],\"description\":\"Person id"
                    " (the number after #) or"
                    " email.\"},\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":8192,\"description\":\"From a cut"
                    " answer's last line.\"}},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "get_staff_coverage",
     .title = "Compare staffing with turnover",
     .description = "For one night (date) or a range of at most 31 nights: the bar and door turnover and receipts"
                    " per hour, the declared staff on shift per hour (people with a labour contract, and the"
                    " owner), the people on shift without a contract shown apart and not counted, and the"
                    " staffing rule: at least one declared person in every hour with receipts, one declared"
                    " person per 45 receipts in an hour, and at most 300.00 EUR of bar turnover per declared"
                    " staff-hour. Nights that fail are listed first, with the hour and rule. Reads only.",
     .schema = "{\"type\":\"object\",\"properties\":{\"date\":{\"type\":\"string\",\"minLength\":10,\"maxLength\":10,\"descri"
                    "ption\":\"YYYY-MM-DD: one night (the day it"
                    " starts).\"},\"from_date\":{\"type\":\"string\",\"minLength\":10,\"maxLength\":10,\"description\":\"YYYY-M"
                    "M-DD: first night of a"
                    " range.\"},\"to_date\":{\"type\":\"string\",\"minLength\":10,\"maxLength\":10,\"description\":\"YYYY-MM-DD"
                    ": last night, at most 31"
                    " nights.\"},\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":8192,\"description\":\"From a cut"
                    " answer's last line.\"}},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "approve_schedule",
     .title = "Approve a month's schedule",
     .description = "Approves the named schedule of a month as the shifts of declared people now stand (normally"
                    " before the month starts, as summarised working time requires), keeping those rows as"
                    " approved, with who approved it and when, so the approved schedule can be shown later and"
                    " later changes show. Refused while the planned shifts break a blocking rule (shift length,"
                    " rest, weekly hours, the norm, contract days, medical check, register entry); the answer"
                    " lists them. Show the schedule to the staff after approving. The change is immediate.",
     .schema = "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"descrip"
                    "tion\":\"YYYY-MM. Default: current month"
                    " (report).\"}},\"required\":[\"month\"],\"additionalProperties\":false}",
     .annotations = 0},
    {.name = "export_schedule",
     .title = "Export the schedule and hours",
     .description = "For the accountant's package and for an inspection: the named schedule as it was approved"
                    " (part schedule) or the worked hours from the recorded shifts (part hours) of a month for"
                    " declared people only, as CSV (UTF-8, ';' separated, dates YYYY-MM-DD). Hours include night"
                    " hours and converted hours per person and the reference-period totals; a shift whose times"
                    " nobody confirmed is marked planned. People without a labour contract are not in it: it is"
                    " the record of the employment contracts. Reads only.",
     .schema = "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\",\"minLength\":7,\"maxLength\":7,\"descrip"
                    "tion\":\"YYYY-MM. Default: current month"
                    " (report).\"},\"part\":{\"type\":\"string\",\"enum\":[\"schedule\",\"hours\"],\"description\":\"schedule as"
                    " approved, hours as"
                    " worked.\"},\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":8192,\"description\":\"From a cut"
                    " answer's last line.\"}},\"required\":[\"month\",\"part\"],\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
};

const declare_table staff_tool_table = {
    .tools = staff_tool_rows,
    .tool_count = STAFF_TOOLS,
};
