#include "systems/venue/reservations/catalog/reservations_tools.h"

static const declare_tool reservations_tool_rows[] = {
    {.name = "list_reservations",
     .title = "List table reservations",
     .description = "Lists the table reservations of one event (event_id) or of every event of one night (date, YYYY-MM-DD"
                    ", the local date the night starts). One line per reservation: id, arrival (local time HH:MM), table,"
                    " party size, guest name, status (active; cancelled; not booked = a booking made here that the website"
                    " refused) and sync mark (in sync; change waiting = a change made here is not yet on the website; last"
                    " change failed). Shows reservations as they will be once waiting changes reach the website. Cancelled"
                    " reservations are left out unless include_cancelled is true. Shows at most 64 reservations of one event"
                    " per call and stops earlier when the answer grows long; the last line then says how many were not shown"
                    " and which offset shows them. Times are local. Read-only. Phone, email, notes and history are in get_reservation.",
     .schema = "{\"type\":\"object\",\"properties\":{\"event_id\":{\"type\":\"string\",\"description\":\"The event, as"
                    " a UUID.\"},\"date\":{\"type\":\"string\",\"description\":\"A night as YYYY-MM-DD, the local date the"
                    " night starts.\"},\"include_cancelled\":{\"type\":\"boolean\",\"default\":false,\"description\":\"Also"
                    " list cancelled reservations.\"},\"offset\":{\"type\":\"integer\",\"minimum\":0,\"default\":0,\"description\":\"How"
                    " many reservations to skip, in the order shown; the last line of a result says which offset shows the"
                    " next ones.\"}},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "get_reservation",
     .title = "Show a table reservation",
     .description = "Shows one table reservation by reservation_id (UUID): event, table, party size, arrival (local time)"
                    ", status, guest name, phone, email, language, notes, created/updated/cancelled times (local time), which"
                    " values are still waiting to reach the website, the last change seen on the website, and the history"
                    " of changes requested here with who asked, when, and the outcome (the newest 32). Read-only. Holds the"
                    " guest's personal data: show it only to staff who need it.",
     .schema = "{\"type\":\"object\",\"properties\":{\"reservation_id\":{\"type\":\"string\",\"description\":\"The reservation"
                    ", as a UUID.\"}},\"required\":[\"reservation_id\"],\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "update_reservation",
     .title = "Change a table reservation",
     .description = "Requests a change to one active reservation: table (an id of 1 to 16 bytes), party_size (2 to 6), arrival"
                    " (local time HH:MM) and/or notes (at most 1024 bytes; an empty string removes them). Give reservation_id"
                    " and at least one of these. Checked here first: the party size, the arrival time, and that the table"
                    " is not taken by another active reservation of the same event; a refusal starts with \"Refused:\". The"
                    " change then waits until it is written to the website's reservation system; the answer shows the reservation"
                    " as it will be, marked change waiting. Rules only the website can check come back later as a failed change"
                    " in get_reservation. Does not move a reservation to another event and does not change guest details.",
     .schema = "{\"type\":\"object\",\"properties\":{\"reservation_id\":{\"type\":\"string\",\"description\":\"The reservation"
                    ", as a UUID.\"},\"table\":{\"type\":\"string\",\"description\":\"The new table id, 1 to 16 bytes, for"
                    " example booth-1.\"},\"party_size\":{\"type\":\"integer\",\"minimum\":2,\"maximum\":6,\"description\":\"The"
                    " new number of guests.\"},\"arrival\":{\"type\":\"string\",\"description\":\"The new arrival time, local"
                    ", HH:MM.\"},\"notes\":{\"type\":\"string\",\"description\":\"New staff notes, at most 1024 bytes; an"
                    " empty string removes them.\"}},\"required\":[\"reservation_id\"],\"additionalProperties\":false}",
     .annotations = 0},
    {.name = "cancel_reservation",
     .title = "Cancel a table reservation",
     .description = "Requests the cancellation of one active reservation, with a reason kept on the record (reason, 1 to 128"
                    " bytes, for example \"Guest called to cancel\"). The table is free here at once; the cancellation then"
                    " waits until it is written to the website's reservation system. A refusal starts with \"Refused:\". Undo"
                    " with reinstate_reservation.",
     .schema = "{\"type\":\"object\",\"properties\":{\"reservation_id\":{\"type\":\"string\",\"description\":\"The reservation"
                    ", as a UUID.\"},\"reason\":{\"type\":\"string\",\"description\":\"Why it is cancelled, 1 to 128 bytes.\"}}"
                    ",\"required\":[\"reservation_id\",\"reason\"],\"additionalProperties\":false}",
     .annotations = DECLARE_DESTRUCTIVE},
    {.name = "reinstate_reservation",
     .title = "Reinstate a table reservation",
     .description = "Requests that one cancelled reservation becomes active again, with the same event, table, party size"
                    " and arrival. Refused when that table is now taken by another active reservation of the event; a refusal"
                    " starts with \"Refused:\". The change waits until it is written to the website's reservation system.",
     .schema = "{\"type\":\"object\",\"properties\":{\"reservation_id\":{\"type\":\"string\",\"description\":\"The reservation"
                    ", as a UUID.\"}},\"required\":[\"reservation_id\"],\"additionalProperties\":false}",
     .annotations = 0},
    {.name = "book_reservation",
     .title = "Book a table",
     .description = "Requests a new table reservation for a guest who contacted the club, for example by phone. Needs the"
                    " event (event_id, or date when that night has exactly one event), table (1 to 16 bytes), party_size (2"
                    " to 6), arrival (local time HH:MM) and guest_name (1 to 128 bytes); phone (at most 32 bytes), email (at"
                    " most 128 bytes), notes (at most 1024 bytes) and language (two letters, default en) are optional. Checked"
                    " here first: the party size, the arrival time, that the event is in the calendar and has not ended, and"
                    " that the table is not taken by another active reservation of the event; a refusal starts with \"Refused:\"."
                    " The booking gets its reservation id at once and then waits until it is written to the website's reservation"
                    " system; the answer shows it marked change waiting.",
     .schema = "{\"type\":\"object\",\"properties\":{\"event_id\":{\"type\":\"string\",\"description\":\"The event, as"
                    " a UUID.\"},\"date\":{\"type\":\"string\",\"description\":\"The night, YYYY-MM-DD, when it has one event.\"}"
                    ",\"table\":{\"type\":\"string\",\"description\":\"The table id, 1 to 16 bytes, for example booth-1.\"}"
                    ",\"party_size\":{\"type\":\"integer\",\"minimum\":2,\"maximum\":6},\"arrival\":{\"type\":\"string\",\"description\":\"Arrival"
                    " time, local, HH:MM.\"},\"guest_name\":{\"type\":\"string\",\"description\":\"The guest's name, 1 to"
                    " 128 bytes.\"},\"phone\":{\"type\":\"string\",\"description\":\"At most 32 bytes.\"},\"email\":{\"type\":\"string\""
                    ",\"description\":\"At most 128 bytes.\"},\"notes\":{\"type\":\"string\",\"description\":\"Staff notes"
                    ", at most 1024 bytes.\"},\"language\":{\"type\":\"string\",\"default\":\"en\",\"description\":\"Two lowercase"
                    " letters.\"}},\"required\":[\"table\",\"party_size\",\"arrival\",\"guest_name\"],\"additionalProperties\":false}",
     .annotations = 0},
};

const declare_table reservations_tool_table = {
    .tools = reservations_tool_rows,
    .tool_count = sizeof reservations_tool_rows / sizeof reservations_tool_rows[0],
};
