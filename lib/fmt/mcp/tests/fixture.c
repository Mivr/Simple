#include <stdint.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/mcp/mcp.h"

enum { ARENA_MAX = 1 << 16, TEXT_MAX = 4096, BODY_MAX = 1 << 15, BACK_MAX = 1 << 17 };

typedef struct fx_ctx_t {
    unsigned calls;
    bool saw_own_ctx;
} fx_ctx_t;

static _Alignas(64) unsigned char g_arena_mem[ARENA_MAX];
static _Alignas(64) unsigned char g_back_mem[BACK_MAX];
static char g_text_mem[TEXT_MAX];
static char g_body_mem[BODY_MAX];
static size_t g_arena_cap = ARENA_MAX;
static size_t g_text_cap = TEXT_MAX;
static size_t g_body_cap = BODY_MAX;
static core_arena_t g_arena;
static core_arena_t g_back;
static core_buf_t g_text;
static core_buf_t g_body;
static mcp_out_t g_out;
static fx_ctx_t g_ctx;
static char g_join[8192];

core_str_t fx_s(const char *c);
void fx_caps(size_t arena, size_t text, size_t body);
const mcp_server_t *fx_server(void);
const mcp_server_t *fx_server_with_schema(const char *schema);
const mcp_server_t *fx_server_without_call(void);
const mcp_server_t *fx_server_with_flags(uint8_t flags);
const mcp_server_t *fx_server_bare(void);
bool fx_post(const mcp_server_t *srv, const char *version, const char *method, const char *name, const char *body);
uint16_t fx_status(void);
bool fx_has_body(void);
size_t fx_body_len(void);
size_t fx_arena_used(void);
unsigned fx_tool_calls(void);
bool fx_tool_saw_ctx(void);
const json_value_t *fx_root(void);
const json_value_t *fx_at(const json_value_t *root, const char *path);
bool fx_str_is(const json_value_t *root, const char *path, const char *want);
bool fx_i64_is(const json_value_t *root, const char *path, int64_t want);
bool fx_bool_is(const json_value_t *root, const char *path, bool want);
json_type_t fx_type(const json_value_t *root, const char *path);
size_t fx_len(const json_value_t *root, const char *path);
bool fx_is_result(const json_value_t *root);
bool fx_is_error(const json_value_t *root, int64_t code);
const char *fx_join(const char *a, const char *b, const char *c);
core_str_t fx_body(void);

core_str_t fx_s(const char *c) { return core_str_from_cstr(c); }

static void note_call(void *ctx) {
    fx_ctx_t *c = ctx;
    c->calls += 1;
    c->saw_own_ctx = ctx == &g_ctx;
}

static bool echo_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    note_call(ctx);
    *is_error = false;
    if (args == NULL) {
        core_buf_put_str(text, fx_s("absent"));
        return !core_buf_overflow(text);
    }
    return json_write(text, args);
}

static bool lookup_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    core_str_t q = {NULL, 0};
    note_call(ctx);
    *is_error = !json_get_str(json_obj_get(args, fx_s("q")), &q) || core_str_eq(q, fx_s("missing"));
    core_buf_put_str(text, *is_error ? fx_s("no such entry") : fx_s("found: "));
    if (!*is_error) {
        core_buf_put_str(text, q);
    }
    return !core_buf_overflow(text);
}

static bool greet_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    (void)args;
    note_call(ctx);
    *is_error = false;
    core_buf_put_str(text, fx_s("bonjour \"tout\" \\ le\nmonde\x01"));
    return !core_buf_overflow(text);
}

static bool broken_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    (void)args;
    note_call(ctx);
    *is_error = false;
    core_buf_put_str(text, fx_s("partial"));
    return false;
}

static bool garbled_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    (void)args;
    note_call(ctx);
    *is_error = false;
    core_buf_put_str(text, fx_s("bad \xff byte"));
    return true;
}

static const char k_lookup_schema[] = "{ \"type\" : \"object\",\n \"properties\": {\"q\": {\"type\": \"string\", "
                                      "\"enum\": [\"a\", \"b\"]}, \"n\": {\"type\": \"integer\", \"minimum\": "
                                      "-1.5e3, \"nullable\": null, \"deprecated\": false}},\n \"required\": [\"q\"], "
                                      "\"additionalProperties\": false }";

static mcp_tool_t g_tools[5];
static mcp_toolset_t g_set;
static mcp_server_t g_server;
static mcp_tool_t g_one_tool;
static mcp_toolset_t g_one_set;
static mcp_server_t g_one_server;

static mcp_tool_t tool(const char *name, const char *title, const char *description, const char *schema,
                       mcp_tool_fn call) {
    mcp_tool_t t = {fx_s(name), fx_s(title), fx_s(description), fx_s(schema), call, MCP_TOOL_READ_ONLY};
    return t;
}

static mcp_server_t server(mcp_toolset_t *set, const mcp_tool_t *tools, size_t n, const char *instructions) {
    mcp_server_t s = {fx_s("example-server"), fx_s("1.0.0"), fx_s(instructions), set, 1, NULL, NULL, NULL, 0};
    *set = (mcp_toolset_t){tools, n, &g_ctx};
    return s;
}

const mcp_server_t *fx_server(void) {
    g_tools[0] = tool("echo", "Echo", "Echoes its arguments.", "{\"type\":\"object\"}", echo_tool);
    g_tools[1] = tool("lookup", "", "", k_lookup_schema, lookup_tool);
    g_tools[2] = tool("caf\xc3\xa9", "Caf\xc3\xa9", "Says hello.", "{\"type\":\"object\"}", greet_tool);
    g_tools[3] = tool("broken", "", "", "{\"type\":\"object\",\"additionalProperties\":false}", broken_tool);
    g_tools[4] = tool("garbled", "", "", "{\"type\":\"object\"}", garbled_tool);
    g_server = server(&g_set, g_tools, 5, "Use the tools to read example data.");
    return &g_server;
}

const mcp_server_t *fx_server_with_schema(const char *schema) {
    g_one_tool = tool("only", "", "", schema, echo_tool);
    g_one_server = server(&g_one_set, &g_one_tool, 1, "");
    return &g_one_server;
}

const mcp_server_t *fx_server_with_flags(uint8_t flags) {
    g_one_tool = tool("only", "", "", "{\"type\":\"object\"}", echo_tool);
    g_one_tool.flags = flags;
    g_one_server = server(&g_one_set, &g_one_tool, 1, "");
    return &g_one_server;
}

const mcp_server_t *fx_server_without_call(void) {
    g_one_tool = tool("nocall", "", "", "{\"type\":\"object\"}", NULL);
    g_one_server = server(&g_one_set, &g_one_tool, 1, "");
    return &g_one_server;
}

const mcp_server_t *fx_server_bare(void) {
    g_one_server = server(&g_one_set, NULL, 0, "");
    return &g_one_server;
}

void fx_caps(size_t arena, size_t text, size_t body) {
    g_arena_cap = arena < ARENA_MAX ? arena : ARENA_MAX;
    g_text_cap = text < TEXT_MAX ? text : TEXT_MAX;
    g_body_cap = body < BODY_MAX ? body : BODY_MAX;
}

static core_str_t header(const char *c) {
    core_str_t absent = {NULL, 0};
    return c == NULL ? absent : fx_s(c);
}

bool fx_post(const mcp_server_t *srv, const char *version, const char *method, const char *name, const char *body) {
    mcp_in_t in = {header(version), header(method), header(name), fx_s(body)};
    g_out.status = 0;
    g_out.has_body = true;
    if (!core_arena_init(&g_arena, g_arena_mem, g_arena_cap) || !core_buf_init(&g_text, g_text_mem, g_text_cap)) {
        return false;
    }
    if (!core_buf_init(&g_body, g_body_mem, g_body_cap)) {
        return false;
    }
    return mcp_handle(srv, &in, &g_arena, &g_text, &g_body, &g_out);
}

const char *fx_join(const char *a, const char *b, const char *c) {
    core_buf_t j;
    if (!core_buf_init(&j, g_join, sizeof g_join)) {
        return "";
    }
    core_buf_put_str(&j, fx_s(a));
    core_buf_put_str(&j, fx_s(b));
    core_buf_put_str(&j, fx_s(c));
    return core_buf_overflow(&j) ? "" : core_buf_cstr(&j);
}

core_str_t fx_body(void) { return core_buf_str(&g_body); }

uint16_t fx_status(void) { return g_out.status; }
bool fx_has_body(void) { return g_out.has_body; }
size_t fx_body_len(void) { return core_buf_len(&g_body); }
size_t fx_arena_used(void) { return core_arena_used(&g_arena); }
unsigned fx_tool_calls(void) { return g_ctx.calls; }
bool fx_tool_saw_ctx(void) { return g_ctx.saw_own_ctx; }

const json_value_t *fx_root(void) {
    const json_value_t *root = NULL;
    if (!core_arena_init(&g_back, g_back_mem, sizeof g_back_mem)) {
        return NULL;
    }
    if (json_parse(&g_back, core_buf_str(&g_body), NULL, &root, NULL) != JSON_OK) {
        return NULL;
    }
    return root;
}

static size_t index_of(core_str_t seg) {
    size_t i = 0;
    if (seg.len == 0) {
        return SIZE_MAX;
    }
    for (size_t k = 0; k < seg.len; k++) {
        if (seg.ptr[k] < '0' || seg.ptr[k] > '9') {
            return SIZE_MAX;
        }
        i = i * 10u + (size_t)(seg.ptr[k] - '0');
    }
    return i;
}

const json_value_t *fx_at(const json_value_t *root, const char *path) {
    core_str_t rest = fx_s(path);
    core_str_t seg = {NULL, 0};
    const json_value_t *v = root;
    while (v != NULL && rest.len > 0) {
        bool more = core_str_split_once(rest, fx_s(">"), &seg, &rest);
        v = json_type(v) == JSON_ARRAY ? json_at(v, index_of(seg)) : json_obj_get(v, seg);
        if (!more) {
            break;
        }
    }
    return v;
}

bool fx_str_is(const json_value_t *root, const char *path, const char *want) {
    core_str_t s = {NULL, 0};
    return json_get_str(fx_at(root, path), &s) && core_str_eq(s, fx_s(want));
}

bool fx_i64_is(const json_value_t *root, const char *path, int64_t want) {
    int64_t v = 0;
    return json_get_i64(fx_at(root, path), &v) && v == want;
}

bool fx_bool_is(const json_value_t *root, const char *path, bool want) {
    bool v = !want;
    return json_get_bool(fx_at(root, path), &v) && v == want;
}

json_type_t fx_type(const json_value_t *root, const char *path) { return json_type(fx_at(root, path)); }

size_t fx_len(const json_value_t *root, const char *path) { return json_len(fx_at(root, path)); }

static bool envelope(const json_value_t *root) {
    return json_type(root) == JSON_OBJECT && json_len(root) == 3 && fx_str_is(root, "jsonrpc", "2.0") &&
           fx_at(root, "id") != NULL;
}

bool fx_is_result(const json_value_t *root) {
    return envelope(root) && fx_at(root, "result") != NULL && fx_at(root, "error") == NULL;
}

bool fx_is_error(const json_value_t *root, int64_t code) {
    return envelope(root) && fx_at(root, "result") == NULL && fx_i64_is(root, "error>code", code) &&
           fx_type(root, "error>message") == JSON_STRING;
}
