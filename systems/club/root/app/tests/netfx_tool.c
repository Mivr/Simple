#include <string.h>

#include "lib/base/core/buf.h"
#include "systems/club/root/app/tests/netfx.h"

typedef struct {
    club_env_t env;
} fxn_tool_ctx_t;

static uint64_t ticks_now(const fxn_tool_ctx_t *c) {
    const fxn_probe_slice_t *s = club_slice(&c->env, FXN_SLICE_PROBE);
    return s == NULL ? UINT64_MAX : s->ticks;
}

static bool put_one(fxn_tool_ctx_t *c, uint32_t id, uint32_t value) {
    ev_t command = fxn_put(id, value);
    ev_t facts[1];
    size_t n = 0;
    return club_submit(&c->env, &command, facts, 1, &n) == CLUB_SUBMIT_OK;
}

static bool put_two(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    fxn_tool_ctx_t *c = ctx;
    uint64_t before = ticks_now(c), between, after;
    bool ok = put_one(c, 1, 11u + (uint32_t)before);
    (void)args;
    between = ticks_now(c);
    ok = put_one(c, 2, 22u + (uint32_t)before) && ok;
    after = ticks_now(c);
    core_buf_put_str(text, core_str_from_cstr(ok ? "Stored; ticks " : "Failed; ticks "));
    core_buf_put_u64(text, before);
    core_buf_put_char(text, ' ');
    core_buf_put_u64(text, between);
    core_buf_put_char(text, ' ');
    core_buf_put_u64(text, after);
    *is_error = !ok;
    return !core_buf_overflow(text);
}

static bool show(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    const fxn_tool_ctx_t *c = ctx;
    const fxn_records_slice_t *r = club_slice(&c->env, FXN_SLICE_RECORDS);
    (void)args;
    if (r == NULL) {
        *is_error = true;
        return true;
    }
    core_buf_put_str(text, core_str_from_cstr("records "));
    core_buf_put_u64(text, r->n_stored);
    core_buf_put_str(text, core_str_from_cstr(" rejected "));
    core_buf_put_u64(text, r->n_rejected);
    *is_error = false;
    return !core_buf_overflow(text);
}

static bool bind(void *ctx, const club_env_t *env) {
    fxn_tool_ctx_t *c = ctx;
    c->env = *env;
    return true;
}

static const char k_schema[] = "{\"type\":\"object\"}";

static const mcp_tool_t k_tools[] = {
    {{"put_two", 7}, {"", 0}, {"", 0}, {k_schema, sizeof k_schema - 1u}, put_two, 0},
    {{"show_records", 12}, {"", 0}, {"", 0}, {k_schema, sizeof k_schema - 1u}, show, MCP_TOOL_READ_ONLY},
};

club_toolset_t fxn_toolset = {"fxntool", k_tools, 2, sizeof(fxn_tool_ctx_t), bind};
