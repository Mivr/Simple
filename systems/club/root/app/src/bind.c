#include <string.h>

#include "lib/base/core/buf.h"
#include "systems/club/root/app/src/internal.h"
#include "systems/club/root/app/src/registry.h"
#include "systems/club/root/synctool/synctool.h"

enum { CTX_ALIGN = 64, STATUS_OK = 200 };

static const char k_list_request[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/list\"}";

static size_t round_up(size_t n) {
    return (n + CTX_ALIGN - 1u) / CTX_ALIGN * CTX_ALIGN;
}

static bool counts_fit(void) {
    size_t tools = 0;
    if (app_n_toolsets > APP_TOOLSETS_MAX || app_n_families > APP_TOOLSETS_MAX) {
        return false;
    }
    for (size_t i = 0; i < app_n_toolsets; i++) {
        tools += app_toolsets[i] == NULL ? 0u : app_toolsets[i]->n_tools;
    }
    return tools <= APP_TOOLS_MAX;
}

static bool bind_one(app_t *a, const club_toolset_t *t, size_t *at, void **ctx) {
    size_t bytes = round_up(t->ctx_bytes);
    if (t->bind == NULL || bytes > APP_TOOLCTX_BYTES - *at) {
        return false;
    }
    *ctx = a->toolctx_ + *at;
    memset(*ctx, 0, bytes);
    *at += bytes;
    return t->bind(*ctx, &a->env_);
}

static bool use_adapters(const club_toolset_t *t, void *ctx) {
    return t != &synctool_toolset || synctool_use_adapters(ctx, app_adapters, app_n_adapters);
}

app_rc_t app_bind_toolsets(app_t *a) {
    size_t at = 0;
    if (!counts_fit()) {
        return APP_E_TOOLS;
    }
    a->sink_ = (hub_sink_t){&a->hub_, app_tool_out(a)};
    a->env_ = (club_env_t){hub_slices(&a->hub_), app_tool_sink(a), &a->call_};
    for (size_t i = 0; i < app_n_toolsets; i++) {
        const club_toolset_t *t = app_toolsets[i];
        void *ctx = NULL;
        if (t == NULL || !bind_one(a, t, &at, &ctx) || !use_adapters(t, ctx)) {
            return APP_E_BIND;
        }
        a->toolsets_[i] = (mcp_toolset_t){t->tools, t->n_tools, ctx};
    }
    a->n_toolsets_ = app_n_toolsets;
    return APP_OK;
}

app_rc_t app_self_test(app_t *a) {
    mcp_in_t in = {{NULL, 0}, {NULL, 0}, {NULL, 0}, {k_list_request, sizeof k_list_request - 1u}};
    mcp_out_t out = {0, false};
    core_buf_t text, body;
    if (!core_buf_init(&text, a->text_, sizeof a->text_) || !core_buf_init(&body, a->body_, sizeof a->body_)) {
        return APP_E_TOOLS;
    }
    if (!mcp_handle(&a->server_, &in, &a->arena_, &text, &body, &out) || out.status != STATUS_OK) {
        return APP_E_TOOLS;
    }
    return APP_OK;
}
