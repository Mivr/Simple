#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"

typedef bool (*mcp_tool_fn)(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);

typedef struct {
    core_str_t name, title, description;
    core_str_t input_schema;
    mcp_tool_fn call;
} mcp_tool_t;

typedef struct {
    core_str_t name, version, instructions;
    const mcp_tool_t *tools;
    size_t n_tools;
    void *tool_ctx;
} mcp_server_t;

typedef struct {
    core_str_t protocol_version;
    core_str_t method;
    core_str_t name;
    core_str_t body;
} mcp_in_t;

typedef struct {
    uint16_t status;
    bool has_body;
} mcp_out_t;

bool mcp_handle(const mcp_server_t *srv, const mcp_in_t *in, core_arena_t *scratch, core_buf_t *text_scratch,
                core_buf_t *body, mcp_out_t *out);
