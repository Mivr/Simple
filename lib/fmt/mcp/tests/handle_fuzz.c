#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/mcp/mcp.h"

enum { MAX_INPUT = 8192, ARENA_CAP = 1 << 16, TEXT_CAP = 4096, BODY_CAP = 1 << 16, BACK_CAP = 1 << 18 };
enum { N_VERSIONS = 6, N_METHODS = 7, N_NAMES = 8, HEADER_BYTES = 2, FAMILY_MODE_BIT = 0x80 };

static _Alignas(64) unsigned char g_arena_mem[ARENA_CAP];
static _Alignas(64) unsigned char g_back_mem[BACK_CAP];
static char g_text_mem[TEXT_CAP];
static char g_body_mem[BODY_CAP];

static const char *const k_versions[N_VERSIONS] = {NULL, "2026-07-28", "2025-11-25", "2025-03-26", "2099-01-01", ""};
static const char *const k_methods[N_METHODS] = {NULL,           "tools/call", "tools/list", "server/discover",
                                                 "initialize", "ping",       "x"};
static const char *const k_names[N_NAMES] = {NULL, "echo", "caf\xc3\xa9", "=?base64?Y2Fmw6k=?=", "=?base64?ZWNobw==?=",
                                             "=?base64?!?=", "fail", "every"};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool ok) {
    if (!ok) {
        abort();
    }
}

static core_str_t s(const char *c) { return core_str_from_cstr(c); }

static unsigned g_first_ctx;
static unsigned g_second_ctx;
static unsigned g_admits;
static bool g_refused;

static void require_admitted(const void *ctx, const void *own) {
    require(ctx == own && !g_refused);
}

static bool echo_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    require_admitted(ctx, &g_first_ctx);
    *is_error = false;
    if (args == NULL) {
        core_buf_put_str(text, s("absent"));
        return !core_buf_overflow(text);
    }
    return json_write(text, args);
}

static bool soft_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    require_admitted(ctx, &g_first_ctx);
    *is_error = json_len(args) == 0;
    core_buf_put_str(text, s("caf\xc3\xa9 \"done\"\n"));
    return !core_buf_overflow(text);
}

static bool fail_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    require_admitted(ctx, &g_second_ctx);
    (void)args;
    (void)text;
    *is_error = false;
    return false;
}

static const mcp_tool_t k_first[2] = {
    {{"echo", 4}, {"Echo", 4}, {"Echoes its arguments.", 21}, {"{\"type\":\"object\"}", 17}, echo_tool,
     MCP_TOOL_READ_ONLY},
    {{"caf\xc3\xa9", 5}, {"", 0}, {"", 0}, {"{\"type\":\"object\",\"properties\":{\"q\":{}}}", 39}, soft_tool,
     MCP_TOOL_IDEMPOTENT},
};

static const mcp_tool_t k_second[1] = {
    {{"fail", 4}, {"", 0}, {"", 0}, {"{\"type\":\"object\",\"additionalProperties\":false}", 46}, fail_tool,
     MCP_TOOL_DESTRUCTIVE | MCP_TOOL_IDEMPOTENT},
};

static const mcp_toolset_t k_toolsets[2] = {{k_first, 2, &g_first_ctx}, {k_second, 1, &g_second_ctx}};

static bool admit_two_of_three(void *ctx, size_t toolset, size_t tool, core_buf_t *text) {
    require(ctx == &g_admits && toolset < 2 && tool < k_toolsets[toolset].n_tools);
    g_admits += 1;
    g_refused = g_admits % 3 == 0;
    if (g_refused) {
        core_buf_put_str(text, s("Refused: every third call."));
    }
    return !g_refused;
}

static const mcp_server_t k_server = {
    {"fuzz-server", 11}, {"0.0.1", 5}, {"Fuzz.", 5}, k_toolsets, 2, admit_two_of_three, &g_admits, NULL, 0};

static const mcp_action_t k_actions[3] = {
    {{"read", 4}, {"Echoes.", 7}, {"echo", 4}},
    {{"soft", 4}, {"Answers softly.", 15}, {"caf\xc3\xa9", 5}},
    {{"fail", 4}, {"Fails.", 6}, {"fail", 4}},
};

static const mcp_family_t k_families[1] = {{{"every", 5}, {"Every tool", 10}, {"All tools.", 10}, k_actions, 3}};

static const mcp_server_t k_family_server = {
    {"fuzz-server", 11}, {"0.0.1", 5}, {"Fuzz.", 5}, k_toolsets, 2, admit_two_of_three, &g_admits, k_families, 1};

static core_str_t header(const char *const *table, size_t n, uint8_t pick) {
    core_str_t absent = {NULL, 0};
    const char *c = table[pick % n];
    return c == NULL ? absent : s(c);
}

static bool status_known(uint16_t status) {
    return status == 200 || status == 202 || status == 400 || status == 404 || status == 500;
}

static void require_response_shape(const core_buf_t *body, uint16_t status) {
    core_arena_t back;
    const json_value_t *root = NULL;
    const json_value_t *result;
    const json_value_t *error;
    require(core_arena_init(&back, g_back_mem, sizeof g_back_mem));
    require(json_parse(&back, core_buf_str(body), NULL, &root, NULL) == JSON_OK);
    require(json_type(root) == JSON_OBJECT && json_len(root) == 3);
    require(json_obj_get(root, s("id")) != NULL);
    result = json_obj_get(root, s("result"));
    error = json_obj_get(root, s("error"));
    require((result == NULL) != (error == NULL));
    require(status == 200 || error != NULL);
    require(error == NULL || json_type(json_obj_get(error, s("code"))) == JSON_NUMBER);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_arena_t arena;
    core_buf_t text;
    core_buf_t body;
    mcp_in_t in;
    mcp_out_t out = {0, false};
    if (size < HEADER_BYTES || size > MAX_INPUT) {
        return 0;
    }
    in.protocol_version = header(k_versions, N_VERSIONS, data[0]);
    in.method = header(k_methods, N_METHODS, (uint8_t)(data[0] / N_VERSIONS));
    in.name = header(k_names, N_NAMES, data[1]);
    in.body = (core_str_t){(const char *)data + HEADER_BYTES, size - HEADER_BYTES};
    g_refused = false;
    require(core_arena_init(&arena, g_arena_mem, sizeof g_arena_mem));
    require(core_buf_init(&text, g_text_mem, sizeof g_text_mem) && core_buf_init(&body, g_body_mem, sizeof g_body_mem));
    require(mcp_handle((data[1] & FAMILY_MODE_BIT) != 0 ? &k_family_server : &k_server, &in, &arena, &text, &body,
                       &out));
    require(status_known(out.status) && out.has_body == (out.status != 202));
    require(core_arena_used(&arena) == 0);
    if (!out.has_body) {
        require(core_buf_len(&body) == 0);
        return 0;
    }
    require_response_shape(&body, out.status);
    return 0;
}
