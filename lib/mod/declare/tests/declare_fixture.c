#include "lib/mod/declare/tests/declare_fixture.h"

#include <stdio.h>
#include <string.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/declare/tests/declare_bench.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"

enum { KIND_BASE = EV_SCOPE_SLOT * EV_SCOPE_KINDS, SLOT_ROW = 0, SLOT_TICK = 1 };

static bool refusing;

void declare_fixture_refuse(bool flag) {
    refusing = flag;
}

static void refuser_row(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (refusing) (void)ev_reserve(out, KIND_BASE + SLOT_TICK, sizeof(clock_tick));
}

static const ev_entry *const refuser_slots[] = {&declare_row_entry, &clock_tick_entry};

static const ev_handler refuser_handlers[] = {
    {.kind = KIND_BASE + SLOT_ROW, .least = sizeof(declare_row), .entry = &declare_row_entry, .handle = refuser_row},
};

const ev_module declare_fixture_refuser_module = {.name = "declare.refuser", .handlers = refuser_handlers, .handler_count = 1,
                                          .slots = refuser_slots, .slot_count = 2};

static uint8_t answering;

void fixture_answer(uint8_t mode) {
    answering = mode;
}

static void table_row(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    declare_row row;
    endpoints_verdict verdict;
    unsigned char *place = NULL;
    (void)view;
    (void)head;
    memcpy(&row, payload, sizeof row);
    memset(&verdict, 0, sizeof verdict);
    verdict.address = row.address;
    verdict.row_kind = row.row_kind;
    verdict.row = row.row;
    verdict.verdict = answering == FIXTURE_TOOLS_ONLY && row.row_kind != DECLARE_TOOL ? ENDPOINTS_NOT_FRONT : ENDPOINTS_ACCEPTED;
    memcpy(verdict.hash, row.hash, DECLARE_HASH_BYTES);
    if (answering == FIXTURE_SILENT) return;
    place = ev_reserve(out, KIND_BASE + 1, sizeof verdict);
    if (place == NULL) return;
    memcpy(place, &verdict, sizeof verdict);
    ev_commit(out);
}

static const ev_emit table_emits[] = {{.kind = KIND_BASE + 1, .most = 1, .entry = &endpoints_verdict_entry}};

static const ev_entry *const table_slots[] = {&declare_row_entry, &endpoints_verdict_entry};

static const ev_handler table_handlers[] = {
    {.kind = KIND_BASE, .least = sizeof(declare_row), .entry = &declare_row_entry, .handle = table_row,
     .emits = table_emits, .emit_count = 1},
};

const ev_module fixture_table_module = {.name = "declare.table_stand_in", .handlers = table_handlers, .handler_count = 1,
                                        .slots = table_slots, .slot_count = 2};

static const char list_schema[] = "{\"type\":\"object\",\"additionalProperties\":false}";

static const declare_tool small_tools[] = {
    {.name = "list_things", .title = "List things", .description = "Lists the things in id order.",
     .schema = list_schema, .annotations = DECLARE_READ_ONLY},
    {.name = "add_thing", .title = "Add thing", .description = "Adds a thing and returns its id.",
     .schema = list_schema, .annotations = 0},
    {.name = "drop_thing", .title = "Drop thing", .description = "Drops a thing by id.", .schema = list_schema,
     .annotations = DECLARE_DESTRUCTIVE},
};

static const declare_table small_table = {.tools = small_tools, .tool_count = 3};

static char many_names[BENCH_MANY_TOOLS][BENCH_NAME_BYTES];
static declare_tool many_tools[BENCH_MANY_TOOLS];
static declare_table many_table = {.tools = many_tools, .tool_count = BENCH_MANY_TOOLS};

static const declare_tool front_tools[] = {
    {.name = "front_read", .title = "Front read", .description = "Reads the front.", .schema = list_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "front_write", .title = "Front write", .description = "Writes the front.", .schema = list_schema,
     .annotations = 0},
};

static const declare_family front_families[] = {
    {.name = "front", .title = "Front", .summary = "The front of the house.", .order = 1},
};

static const declare_action front_actions[] = {
    {.family = "front", .name = "read", .summary = "Read it.", .tool = "front_read"},
};

static const declare_server front_server = {.name = "bench-server", .version = "1.0.0", .instructions = "Use the tools.",
                                            .service_email = "reader@example.org", .service_name = "Reader",
                                            .has_directory = 1};

static const declare_endpoint front_endpoints[] = {
    {.path = "/mcp", .verbs = 1, .serve = 1, .order = 0},
};

static const declare_table front_table = {.tools = front_tools, .families = front_families, .actions = front_actions,
                                          .server = &front_server, .endpoints = front_endpoints, .tool_count = 2,
                                          .family_count = 1, .action_count = 1, .endpoint_count = 1};

static declare_table wide_table = {.tools = many_tools, .server = &front_server, .endpoints = front_endpoints,
                                   .tool_count = BENCH_MANY_TOOLS, .endpoint_count = 1};

static void fill_many(void) {
    for (uint32_t index = 0; index < BENCH_MANY_TOOLS; index++) {
        (void)snprintf(many_names[index], BENCH_NAME_BYTES, "tool_%02u", (unsigned)index);
        many_tools[index] = (declare_tool){.name = many_names[index], .title = "Many", .description = "One of many.",
                                           .schema = list_schema, .annotations = 0};
    }
}

static const declare_tool bad_tools[] = {
    {.name = "fine_tool", .title = "Fine", .description = "Fine.", .schema = list_schema, .annotations = 0},
    {.name = "bad_tool", .title = "Bad", .description = "Bad annotations.", .schema = list_schema, .annotations = 3},
};

static const declare_table bad_table = {.tools = bad_tools, .tool_count = 2};

static char huge_names[BENCH_HUGE_TOOLS][BENCH_NAME_BYTES];
static declare_tool huge_tools[BENCH_HUGE_TOOLS];
static declare_family huge_families[BENCH_HUGE_FAMILIES];
static declare_action huge_actions[BENCH_HUGE_ACTIONS];
static declare_endpoint huge_endpoints[BENCH_HUGE_ENDPOINTS];
static char huge_paths[BENCH_HUGE_ENDPOINTS][BENCH_NAME_BYTES];
static declare_table huge_table = {.tools = huge_tools, .families = huge_families, .actions = huge_actions,
                                   .server = &front_server, .endpoints = huge_endpoints,
                                   .tool_count = BENCH_HUGE_TOOLS, .family_count = BENCH_HUGE_FAMILIES,
                                   .action_count = BENCH_HUGE_ACTIONS, .endpoint_count = BENCH_HUGE_ENDPOINTS};

static void fill_huge(void) {
    for (uint32_t index = 0; index < BENCH_HUGE_TOOLS; index++) {
        (void)snprintf(huge_names[index], BENCH_NAME_BYTES, "huge_%03u", (unsigned)index);
        huge_tools[index] = (declare_tool){.name = huge_names[index], .title = "Huge", .description = "One of many.",
                                           .schema = list_schema, .annotations = 0};
    }
    for (uint32_t index = 0; index < BENCH_HUGE_FAMILIES; index++) {
        huge_families[index] = (declare_family){.name = huge_names[index], .title = "Family", .summary = "A family.",
                                                .order = (uint16_t)index};
    }
    for (uint32_t index = 0; index < BENCH_HUGE_ACTIONS; index++) {
        huge_actions[index] = (declare_action){.family = huge_names[index % BENCH_HUGE_FAMILIES], .name = huge_names[index],
                                               .summary = "An action.", .tool = huge_names[index]};
    }
    for (uint32_t index = 0; index < BENCH_HUGE_ENDPOINTS; index++) {
        (void)snprintf(huge_paths[index], BENCH_NAME_BYTES, "/path%02u", (unsigned)index);
        huge_endpoints[index] = (declare_endpoint){.path = huge_paths[index], .verbs = 1, .serve = 1, .order = 0};
    }
}

const declare_table *declare_bench_table(bench_set set) {
    static bool filled;
    if (!filled) {
        fill_many();
        fill_huge();
        filled = true;
    }
    if (set == BENCH_BAD) return &bad_table;
    if (set == BENCH_HUGE) return &huge_table;
    if (set == BENCH_WIDE) return &wide_table;
    if (set == BENCH_MANY) return &many_table;
    return set == BENCH_FRONT ? &front_table : &small_table;
}
