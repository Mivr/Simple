#ifndef LIB_FMT_MCPWRAP_MCPWRAP_H
#define LIB_FMT_MCPWRAP_MCPWRAP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/mcp/mcp.h"

enum {
    MCPWRAP_TOOLSETS = 80,
    MCPWRAP_TOOLS = 160,
    MCPWRAP_FAMILIES = 24,
    MCPWRAP_ACTIONS = 192,
    MCPWRAP_ID_MAX = 256
};

typedef enum mcpwrap_rc { MCPWRAP_ANSWERED = 0, MCPWRAP_CALL, MCPWRAP_FAILED } mcpwrap_rc;

typedef struct mcpwrap_out {
    core_arena_t *arena;
    core_buf_t *text;
    core_buf_t *body;
    core_buf_t *args;
    core_buf_t *id_text;
    mcp_out_t status;
    uint16_t toolset;
    uint16_t tool;
    uint16_t family;
    uint16_t action;
} mcpwrap_out;

typedef struct mcpwrap_work {
    uint8_t phase;
    uint8_t is_error;
    uint8_t captured;
    uint8_t failed;
    uint32_t reserved;
    core_str_t text;
    mcpwrap_out *out;
} mcpwrap_work;

typedef struct mcpwrap_server {
    mcp_server_t server;
    mcp_toolset_t toolsets[MCPWRAP_TOOLSETS];
    mcp_tool_t tools[MCPWRAP_TOOLS];
    mcp_family_t families[MCPWRAP_FAMILIES];
    mcp_action_t actions[MCPWRAP_ACTIONS];
    mcpwrap_work work;
} mcpwrap_server;

typedef struct mcpwrap_reply {
    mcp_in_t headers;
    core_str_t id_text;
    uint16_t family;
    uint16_t action;
    uint8_t is_error;
    uint8_t failed;
    uint8_t reserved[2];
    core_str_t text;
} mcpwrap_reply;

void mcpwrap_bind(mcpwrap_server *server);
mcpwrap_rc mcpwrap_route(mcpwrap_server *server, const mcp_in_t *request, mcpwrap_out *out);
bool mcpwrap_answer(mcpwrap_server *server, const mcpwrap_reply *reply, mcpwrap_out *out);
bool mcpwrap_bad_id(mcpwrap_out *out);

#endif
