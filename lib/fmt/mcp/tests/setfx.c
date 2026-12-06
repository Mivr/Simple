#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/mcp/mcp.h"

typedef struct sfx_ctx_t {
    const char *label;
    unsigned calls;
} sfx_ctx_t;

typedef struct sfx_admit_t {
    bool answer;
    const char *text;
    unsigned calls;
    size_t toolset;
    size_t tool;
} sfx_admit_t;

const mcp_server_t *sfx_server(bool empty_middle);
const mcp_server_t *sfx_server_duplicate(bool across_toolsets);
const mcp_server_t *sfx_server_null_toolsets(void);
const mcp_server_t *sfx_admitting(const mcp_server_t *srv, bool answer, const char *text);
unsigned sfx_tool_calls(size_t ctx);
unsigned sfx_admit_calls(void);
size_t sfx_admitted_toolset(void);
size_t sfx_admitted_tool(void);

static sfx_ctx_t g_ctxs[3] = {{"first", 0}, {"second", 0}, {"empty", 0}};
static sfx_admit_t g_admit;
static mcp_server_t g_server;

static core_str_t s(const char *c) { return core_str_from_cstr(c); }

static bool say_label(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    sfx_ctx_t *c = ctx;
    (void)args;
    c->calls += 1;
    *is_error = false;
    core_buf_put_str(text, s(c->label));
    return !core_buf_overflow(text);
}

static mcp_tool_t tool(const char *name) {
    mcp_tool_t t = {s(name), s(""), s(""), s("{\"type\":\"object\"}"), say_label, MCP_TOOL_IDEMPOTENT};
    return t;
}

static mcp_tool_t g_first[2];
static mcp_tool_t g_second[2];
static mcp_tool_t g_repeat[3];
static mcp_toolset_t g_sets[3];

static mcp_server_t server(size_t n_toolsets) {
    mcp_server_t srv = {s("set-server"), s("2.0.0"), s(""), g_sets, n_toolsets, NULL, NULL, NULL, 0};
    return srv;
}

const mcp_server_t *sfx_server(bool empty_middle) {
    g_first[0] = tool("alpha");
    g_first[1] = tool("beta");
    g_second[0] = tool("gamma");
    g_second[1] = tool("delta");
    g_sets[0] = (mcp_toolset_t){g_first, 2, &g_ctxs[0]};
    g_sets[1] = (mcp_toolset_t){NULL, 0, &g_ctxs[2]};
    g_sets[empty_middle ? 2 : 1] = (mcp_toolset_t){g_second, 2, &g_ctxs[1]};
    g_server = server(empty_middle ? 3 : 2);
    return &g_server;
}

const mcp_server_t *sfx_server_duplicate(bool across_toolsets) {
    g_repeat[0] = tool("alpha");
    g_repeat[1] = tool("beta");
    g_repeat[2] = tool(across_toolsets ? "gamma" : "alpha");
    g_second[0] = tool("delta");
    g_second[1] = tool("beta");
    g_sets[0] = (mcp_toolset_t){g_repeat, 3, &g_ctxs[0]};
    g_sets[1] = (mcp_toolset_t){g_second, 2, &g_ctxs[1]};
    g_server = server(across_toolsets ? 2 : 1);
    return &g_server;
}

const mcp_server_t *sfx_server_null_toolsets(void) {
    g_server = server(1);
    g_server.toolsets = NULL;
    return &g_server;
}

static bool admit(void *ctx, size_t toolset, size_t tool_index, core_buf_t *text) {
    sfx_admit_t *a = ctx;
    a->calls += 1;
    a->toolset = toolset;
    a->tool = tool_index;
    core_buf_put_str(text, s(a->text));
    return a->answer;
}

const mcp_server_t *sfx_admitting(const mcp_server_t *srv, bool answer, const char *text) {
    g_admit = (sfx_admit_t){answer, text, 0, SIZE_MAX, SIZE_MAX};
    g_server = *srv;
    g_server.admit = admit;
    g_server.admit_ctx = &g_admit;
    return &g_server;
}

unsigned sfx_tool_calls(size_t ctx) { return ctx < 3 ? g_ctxs[ctx].calls : 0; }
unsigned sfx_admit_calls(void) { return g_admit.calls; }
size_t sfx_admitted_toolset(void) { return g_admit.toolset; }
size_t sfx_admitted_tool(void) { return g_admit.tool; }
