#include "systems/front/system/front_table.h"

#include "lib/fmt/httproute/httproute.h"

static const char front_instructions[] =
    "Runs one venue: its events, people, staff, money, point of sale, bank, supplier invoices, notifications and "
    "more, some of it mirrored from outside systems. Each tool covers one area: call it with action, which names "
    "what to do, and that action's arguments; the tool's description lists its actions. Each area says whether its "
    "changes are immediate or wait for an outside system. Times are the venue's local time unless a tool says "
    "otherwise.";

const declare_server front_server = {.name = "simple-club", .version = "0.2.0", .instructions = front_instructions,
                                     .service_email = "invoice-reader@service.invalid", .has_directory = 1};

const declare_tool front_tools[FRONT_TOOLS] = {
    {.name = "list_notifications",
     .title = "List notifications",
     .description = "Lists the notifications the system raised for the team, newest first: an invoice unpaid after its due date, a "
                   "payment request past its due date, a card income gap (a night whose card payments exceed the card payments on "
                   "its fiscal receipts) and an adapter that keeps failing to reach an outside system. By default only open ones; "
                   "give status done or all to see the others, and from_date / to_date (YYYY-MM-DD, the local date on which it was "
                   "raised) to narrow the range. Each line gives the notification id to pass to mark_notification_done, whether it "
                   "is open or done, what it is about and for which record, its night and amount when they matter, its title and "
                   "when it was raised, and for a done one who marked it done, when and the note. At most 24000 bytes per answer; "
                   "the rest is fetched with offset. Reads only; changes nothing.",
     .schema = "{\"type\":\"object\",\"properties\":{\"status\":{\"type\":\"string\",\"enum\":[\"open\",\"done\",\"all\"],\"description\":\"open (default),"
               " done or all\"},\"from_date\":{\"type\":\"string\",\"description\":\"YYYY-MM-DD, first local date raised\"},\"to_date\":{\"type\":\"string\","
               "\"description\":\"YYYY-MM-DD, last local date raised\"},\"offset\":{\"type\":\"integer\","
               "\"minimum\":0,\"maximum\":2048,\"description\":\"notifications to skip,"
               " from a previous answer\"}},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "mark_notification_done",
     .title = "Mark a notification done",
     .description = "Marks one notification done: a person has dealt with it. Give notification_id (from list_notifications) and, "
                   "optionally, a note of at most 160 bytes saying what was done. Done is final: it cannot be reopened, and the "
                   "same record (that invoice, payment request, night or adapter) never raises a notification of the same kind "
                   "again. Marking a done notification again changes nothing and answers Unchanged. The change is immediate and "
                   "lives only in this system; it does not pay, fix or send anything.",
     .schema = "{\"type\":\"object\",\"properties\":{\"notification_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":2048,"
               "\"description\":\"id from list_notifications\"},"
               "\"note\":{\"type\":\"string\",\"description\":\"what was done, at most 160 bytes\"}},"
               "\"required\":[\"notification_id\"],\"additionalProperties\":false}",
     .annotations = DECLARE_DESTRUCTIVE | DECLARE_IDEMPOTENT},
};

const declare_family front_families[FRONT_FAMILIES] = {
    {.name = "calendar", .title = "Calendar",
     .summary = "The venue's calendar: published events, events by night and event series. Reads only.", .order = 0},
    {.name = "people", .title = "People",
     .summary = "The venue's people (staff and owners) and their sign-in emails. Changes are immediate.", .order = 1},
    {.name = "feedback", .title = "Feedback",
     .summary = "Feature requests and bug reports about this server, with comments and statuses. Changes are immediate.", .order = 3},
    {.name = "reservations", .title = "Table reservations",
     .summary = "Table reservations of club events, mirrored with the website. Changes wait until the website has them.", .order = 6},
    {.name = "shifts", .title = "Staff shifts",
     .summary = "Staff shifts of club events, series default shifts and staff positions. Changes are immediate.", .order = 7},
    {.name = "notifications", .title = "Notifications",
     .summary = "Notifications the system raised for the team: unpaid invoices, overdue payment requests, card income gaps, "
               "failing outside systems. Changes are immediate.",
     .order = 9},
    {.name = "labour", .title = "Labour records",
     .summary = "Labour records from the recorded shifts, never changed here. Changes are immediate.", .order = 14},
};

const declare_action front_actions[FRONT_ACTIONS] = {
    {.family = "calendar", .name = "upcoming", .summary = "Upcoming published events, soonest first, with times in UTC.",
     .tool = "list_upcoming_events"},
    {.family = "calendar", .name = "find",
     .summary = "Events of one night or a range of nights, past or future, with the event ids other tools take.",
     .tool = "find_events"},
    {.family = "calendar", .name = "series", .summary = "Event series with their ids and number of upcoming events.",
     .tool = "list_series"},
    {.family = "people", .name = "list", .summary = "People in id order; removed ones only with include_removed.",
     .tool = "list_people"},
    {.family = "people", .name = "add", .summary = "Add a person; returns the new id.", .tool = "add_person"},
    {.family = "people", .name = "update", .summary = "Rename a person or set or clear the sign-in email.",
     .tool = "update_person"},
    {.family = "people", .name = "remove", .summary = "Remove a person from the active list; cannot be undone.",
     .tool = "remove_person"},
    {.family = "feedback", .name = "request", .summary = "Ask for a new function of this server.", .tool = "request_feature"},
    {.family = "feedback", .name = "report", .summary = "Report that something on this server does not work.",
     .tool = "report_bug"},
    {.family = "feedback", .name = "list", .summary = "Requests and reports, most recently changed first, 20 per call.",
     .tool = "list_requests"},
    {.family = "feedback", .name = "get", .summary = "One request in full, with history and comments.", .tool = "get_request"},
    {.family = "feedback", .name = "comment", .summary = "Add a comment to a request.", .tool = "comment_on_request"},
    {.family = "feedback", .name = "edit", .summary = "Change the title or body of your own open request.",
     .tool = "edit_request"},
    {.family = "feedback", .name = "withdraw", .summary = "Withdraw your own open request.", .tool = "withdraw_request"},
    {.family = "feedback", .name = "set_status", .summary = "Move a request to another status.", .tool = "set_request_status"},
    {.family = "reservations", .name = "list", .summary = "Reservations of one event or one night.", .tool = "list_reservations"},
    {.family = "reservations", .name = "get", .summary = "One reservation in full, with its history.", .tool = "get_reservation"},
    {.family = "reservations", .name = "update", .summary = "Change table, party size, arrival or notes.",
     .tool = "update_reservation"},
    {.family = "reservations", .name = "cancel", .summary = "Cancel a reservation, with a reason.", .tool = "cancel_reservation"},
    {.family = "reservations", .name = "reinstate", .summary = "Make a cancelled reservation active again.",
     .tool = "reinstate_reservation"},
    {.family = "reservations", .name = "book", .summary = "Book a table for a guest.", .tool = "book_reservation"},
    {.family = "shifts", .name = "list", .summary = "Shifts by event, night, range of nights or person.", .tool = "list_shifts"},
    {.family = "shifts", .name = "mine", .summary = "Your own upcoming shifts.", .tool = "my_shifts"},
    {.family = "shifts", .name = "assign", .summary = "Put a person on a shift.", .tool = "assign_shift"},
    {.family = "shifts", .name = "unassign", .summary = "Take a person off a shift; the shift stays open.",
     .tool = "unassign_shift"},
    {.family = "shifts", .name = "add", .summary = "Add one shift to one event.", .tool = "add_shift"},
    {.family = "shifts", .name = "remove", .summary = "Remove one open shift from one event.", .tool = "remove_shift"},
    {.family = "shifts", .name = "list_defaults", .summary = "Default shifts of event series.", .tool = "list_default_shifts"},
    {.family = "shifts", .name = "set_defaults", .summary = "Replace the default shifts of a series.",
     .tool = "set_default_shifts"},
    {.family = "shifts", .name = "list_positions", .summary = "Staff positions with default pay.", .tool = "list_positions"},
    {.family = "shifts", .name = "set_position", .summary = "Add a position or change its name or pay.", .tool = "set_position"},
    {.family = "notifications", .name = "list", .summary = "Notifications, newest first; open ones by default.",
     .tool = "list_notifications"},
    {.family = "notifications", .name = "mark_done", .summary = "Mark a notification done, with an optional note; final.",
     .tool = "mark_notification_done"},
    {.family = "labour", .name = "contracts", .summary = "Contracts and position roles.", .tool = "list_contracts"},
    {.family = "labour", .name = "set_contract", .summary = "Record or change a signed contract.", .tool = "set_contract"},
    {.family = "labour", .name = "set_role", .summary = "Count a position as bar, door or neither.", .tool = "set_role"},
    {.family = "labour", .name = "report", .summary = "Hours per declared person and week; findings.",
     .tool = "get_labour_report"},
    {.family = "labour", .name = "coverage", .summary = "Declared staff per hour against turnover.",
     .tool = "get_staff_coverage"},
    {.family = "labour", .name = "approve_schedule", .summary = "Approve a month's schedule as it stands.",
     .tool = "approve_schedule"},
    {.family = "labour", .name = "export", .summary = "A month's approved schedule or hours, as CSV.", .tool = "export_schedule"},
};

const declare_endpoint front_endpoints[FRONT_ENDPOINTS] = {
    {.path = "/mcp", .verbs = 1 << (HTTPROUTE_POST - 1), .serve = 1, .order = 0},
};

const declare_table front_table = {.families = front_families, .actions = front_actions, .server = &front_server,
                                   .endpoints = front_endpoints, .tools = front_tools, .family_count = FRONT_FAMILIES,
                                   .action_count = FRONT_ACTIONS, .endpoint_count = FRONT_ENDPOINTS,
                                   .tool_count = FRONT_TOOLS};
