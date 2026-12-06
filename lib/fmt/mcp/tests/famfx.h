#ifndef MCP_TESTS_FAMFX_H
#define MCP_TESTS_FAMFX_H

#include <stddef.h>

#include "lib/fmt/mcp/mcp.h"

typedef enum famfx_variant_t {
    FAMFX_FINE = 0,
    FAMFX_NULL_FAMILIES,
    FAMFX_NO_ACTIONS,
    FAMFX_NULL_ACTIONS,
    FAMFX_EMPTY_FAMILY_NAME,
    FAMFX_EMPTY_ACTION_NAME,
    FAMFX_EMPTY_ACTION_TOOL,
    FAMFX_NULL_SUMMARY,
    FAMFX_TWIN_FAMILIES,
    FAMFX_TWIN_ACTIONS,
    FAMFX_UNKNOWN_TOOL,
    FAMFX_TOOL_IN_NO_ACTION,
    FAMFX_TOOL_IN_TWO_ACTIONS,
    FAMFX_INCOMPATIBLE_TYPE,
    FAMFX_INCOMPATIBLE_ITEMS
} famfx_variant_t;

const mcp_server_t *famfx_server(famfx_variant_t variant);
const mcp_server_t *famfx_admitting(void);
unsigned famfx_tool_calls(size_t toolset);
unsigned famfx_admit_calls(void);
size_t famfx_admitted_toolset(void);
size_t famfx_admitted_tool(void);
#endif
