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

const declare_family front_families[FRONT_FAMILIES] = {
    {.name = "people", .title = "People",
     .summary = "The venue's people (staff and owners) and their sign-in emails. Changes are immediate.", .order = 1},
    {.name = "reservations", .title = "Table reservations",
     .summary = "Table reservations of club events, mirrored with the website. Changes wait until the website has them.",
     .order = 6},
};

const declare_action front_actions[FRONT_ACTIONS] = {
    {.family = "people", .name = "list", .summary = "People in id order; removed ones only with include_removed.",
     .tool = "list_people"},
    {.family = "people", .name = "add", .summary = "Add a person; returns the new id.", .tool = "add_person"},
    {.family = "people", .name = "update", .summary = "Rename a person or set or clear the sign-in email.",
     .tool = "update_person"},
    {.family = "people", .name = "remove", .summary = "Remove a person from the active list; cannot be undone.",
     .tool = "remove_person"},
    {.family = "reservations", .name = "list", .summary = "Reservations of one event or one night.",
     .tool = "list_reservations"},
    {.family = "reservations", .name = "get", .summary = "One reservation in full, with its history.",
     .tool = "get_reservation"},
    {.family = "reservations", .name = "update", .summary = "Change table, party size, arrival or notes.",
     .tool = "update_reservation"},
    {.family = "reservations", .name = "cancel", .summary = "Cancel a reservation, with a reason.",
     .tool = "cancel_reservation"},
    {.family = "reservations", .name = "reinstate", .summary = "Make a cancelled reservation active again.",
     .tool = "reinstate_reservation"},
    {.family = "reservations", .name = "book", .summary = "Book a table for a guest.", .tool = "book_reservation"},
};

const declare_endpoint front_endpoints[FRONT_ENDPOINTS] = {
    {.path = "/mcp", .verbs = 1 << (HTTPROUTE_POST - 1), .serve = 1, .order = 0},
};

const declare_table front_table = {.families = front_families, .actions = front_actions, .server = &front_server,
                                   .endpoints = front_endpoints, .family_count = FRONT_FAMILIES,
                                   .action_count = FRONT_ACTIONS, .endpoint_count = FRONT_ENDPOINTS};
