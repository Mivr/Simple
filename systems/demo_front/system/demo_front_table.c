#include "systems/demo_front/system/demo_front_table.h"

#include "lib/fmt/httproute/httproute.h"

const declare_server demo_front_server = {
    .name = "demo",
    .version = "0.1.0",
    .instructions = "A sample server with 64 counters. Call the counter family with action add or show.",
    .has_directory = 1};

const declare_family demo_front_families[DEMO_FRONT_FAMILIES] = {
    {.name = "counter", .title = "Counters", .summary = "Add to and show the sample's 64 counters.", .order = 0},
};

const declare_action demo_front_actions[DEMO_FRONT_ACTIONS] = {
    {.family = "counter", .name = "add", .summary = "Add an amount to a counter and answer its new total.",
     .tool = "counter_add"},
    {.family = "counter", .name = "show", .summary = "Answer a counter's total.", .tool = "counter_show"},
};

const declare_endpoint demo_front_endpoints[DEMO_FRONT_ENDPOINTS] = {
    {.path = "/mcp", .verbs = 1 << (HTTPROUTE_POST - 1), .serve = 1, .order = 0},
};

const declare_table demo_front_table = {.families = demo_front_families, .actions = demo_front_actions,
                                        .server = &demo_front_server, .endpoints = demo_front_endpoints,
                                        .family_count = DEMO_FRONT_FAMILIES, .action_count = DEMO_FRONT_ACTIONS,
                                        .endpoint_count = DEMO_FRONT_ENDPOINTS};
