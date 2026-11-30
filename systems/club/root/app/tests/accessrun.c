#include <string.h>

#include "lib/base/core/buf.h"
#include "systems/club/root/app/tests/accessfx.h"
#include "systems/club/root/app/tests/appfx.h"
#include "systems/club/root/app/tests/netfx.h"

enum { FXA_LINES = 64, FXA_LINE = APP_ACCESS_LINE_MAX + 1, FXA_HEADER = 4096, FXA_BODY = 1024 };

static const char k_body_head[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"";

static char g_lines[FXA_LINES][FXA_LINE];
static size_t g_n_lines;
static char g_header[FXA_HEADER];
static char g_body[FXA_BODY];

static void keep_line(void *ctx, core_str_t text) {
    size_t len = text.len < FXA_LINE - 1u ? text.len : FXA_LINE - 1u;
    (void)ctx;
    if (g_n_lines < FXA_LINES) {
        memset(g_lines[g_n_lines], 0, FXA_LINE);
        memcpy(g_lines[g_n_lines], text.ptr, len);
        g_n_lines++;
    }
}

void fxa_forget_lines(void) {
    memset(g_lines, 0, sizeof g_lines);
    g_n_lines = 0;
}

size_t fxa_lines(void) {
    return g_n_lines;
}

const char *fxa_line(size_t at) {
    return at < g_n_lines ? g_lines[at] : "";
}

bool fxa_logged(const char *needle) {
    for (size_t slot = 0; slot < g_n_lines; slot++) {
        if (strstr(g_lines[slot], needle) != NULL) {
            return true;
        }
    }
    return false;
}

void fxa_prepare(app_t *a) {
    fxn_reset();
    fxa_forget_lines();
    app_use_https(a, fxn_https());
    app_use_clocks(a, fx_mono(), fx_wall());
    app_use_log(a, (app_log_t){NULL, keep_line});
}

bool fxa_open_with(app_t *a, const char *mode, const char *extra, app_replay_t *replayed) {
    if (!fx_start()) {
        return false;
    }
    fx_set_now(FXA_NOW);
    fxa_prepare(a);
    return fx_credentials_with_access(a, mode, extra) && app_open(a, fx_fs(), NULL, 0, replayed) == APP_OK;
}

bool fxa_open(app_t *a, const char *mode, app_replay_t *replayed) {
    return fxa_open_with(a, mode, "", replayed);
}

const char *fxa_header(const char *token) {
    core_buf_t out;
    if (token == NULL || !core_buf_init(&out, g_header, sizeof g_header)) {
        return "";
    }
    core_buf_put_str(&out, core_str_from_cstr("Cf-Access-Jwt-Assertion: "));
    core_buf_put_str(&out, core_str_from_cstr(token));
    core_buf_put_str(&out, core_str_from_cstr("\r\n"));
    return core_buf_overflow(&out) ? "" : core_buf_cstr(&out);
}

core_str_t fxa_method(app_t *a, const char *token, const char *method, const char *params) {
    app_serve_t kind;
    core_buf_t out;
    const char *raw;
    if (!core_buf_init(&out, g_body, sizeof g_body)) {
        return (core_str_t){NULL, 0};
    }
    core_buf_put_str(&out, core_str_from_cstr(k_body_head));
    core_buf_put_str(&out, core_str_from_cstr(method));
    core_buf_put_str(&out, core_str_from_cstr("\",\"params\":"));
    core_buf_put_str(&out, core_str_from_cstr(params));
    core_buf_put_char(&out, '}');
    raw = fx_post(fxa_header(token), core_buf_cstr(&out));
    return fx_serve(a, raw, strlen(raw), false, &kind);
}

core_str_t fxa_call(app_t *a, const char *token, const char *tool) {
    app_serve_t kind;
    return fx_call(a, fxa_header(token), tool, "{}", &kind);
}

bool fxa_turns(app_t *a) {
    for (size_t slot = 0; slot < APP_ADAPTERS_MAX + APP_NET_REFUSALS_MAX && app_net_pending(a); slot++) {
        if (app_net_turn(a, fx_mono(), fx_wall()) != APP_OK) {
            return false;
        }
    }
    return !app_net_pending(a);
}

bool fxa_bare(core_str_t reply, unsigned status) {
    size_t end;
    if (reply.ptr == NULL || fx_status(reply) != status) {
        return false;
    }
    end = core_str_find(reply, core_str_from_cstr("\r\n\r\n"));
    return end != CORE_NPOS && end + 4u == reply.len &&
           core_str_find(reply, core_str_from_cstr("Content-Length: 0\r\n")) != CORE_NPOS;
}
