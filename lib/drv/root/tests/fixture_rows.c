#include <stdint.h>
#include <stdio.h>

#include "lib/drv/root/tests/fixture_rows.h"
#include "lib/fmt/httproute/httproute.h"
#include "lib/mod/declare/declare.h"

enum { ROW_TOOLS = 57, ROW_NAME_BYTES = 16 };

static const char tool_schema[] = "{\"type\":\"object\",\"additionalProperties\":false}";

static char tool_names[ROW_TOOLS][ROW_NAME_BYTES];
static declare_tool tools[ROW_TOOLS];

static const declare_family families[] = {
    {.name = "desk", .title = "Desk", .summary = "The desk of the house.", .order = 1},
};

static const declare_server server = {.name = "rows-server", .version = "1.0.0", .instructions = "Use the tools.",
                                      .service_email = "reader@example.org", .service_name = "Reader",
                                      .has_directory = 1};

static const declare_endpoint endpoints[] = {
    {.path = "/mcp", .verbs = 1 << (HTTPROUTE_POST - 1), .serve = 1, .order = 0},
};

static declare_table table = {.tools = tools, .families = families, .server = &server, .endpoints = endpoints,
                              .tool_count = ROW_TOOLS, .family_count = 1, .endpoint_count = 1};

const declare_table *fx_rows_table(void) {
    for (uint32_t index = 0; index < ROW_TOOLS; index++) {
        (void)snprintf(tool_names[index], ROW_NAME_BYTES, "tool_%02u", (unsigned)index);
        tools[index] = (declare_tool){.name = tool_names[index], .title = "Tool", .description = "One tool of many.",
                                      .schema = tool_schema, .annotations = 0};
    }
    return &table;
}
