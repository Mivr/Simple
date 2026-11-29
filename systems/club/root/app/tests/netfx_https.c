#include <string.h>

#include "lib/base/core/buf.h"
#include "systems/club/root/app/tests/accessfx.h"
#include "systems/club/root/app/tests/appfx.h"
#include "systems/club/root/app/tests/netfx.h"

enum { FXN_KEY_PATH_BYTES = 21, FXN_BEARER_BYTES = 7 };

static const char k_key_path[] = "/cdn-cgi/access/certs";
static const char k_bearer[] = "Bearer ";

static fxn_answer_t g_script[FXN_SCRIPT_MAX];
static fxn_seen_t g_seen[FXN_SCRIPT_MAX];
static uint32_t g_retry_after[FXN_SCRIPT_MAX];
static size_t g_n_script;
static size_t g_calls;
static bool g_overcalled;
static fxn_answer_t g_keys;
static fxn_seen_t g_key_seen;
static size_t g_key_fetches;
static void (*g_during)(void *ctx);
static void *g_during_ctx;
static bool g_presence_only;

void fxn_reset_https(void) {
    memset(g_script, 0, sizeof g_script);
    memset(g_seen, 0, sizeof g_seen);
    memset(g_retry_after, 0, sizeof g_retry_after);
    g_n_script = 0;
    g_calls = 0;
    g_overcalled = false;
}

void fxn_reset_keys(void) {
    g_keys = (fxn_answer_t){APP_HTTPS_OK, 200, fxa_doc_one, strlen(fxa_doc_one), 0};
    memset(&g_key_seen, 0, sizeof g_key_seen);
    g_key_fetches = 0;
    g_during = NULL;
    g_during_ctx = NULL;
    g_presence_only = false;
}

void fxn_record_authorization_presence_only(bool presence_only) {
    g_presence_only = presence_only;
}

void fxn_keys_answer(app_https_rc_t rc, uint16_t status, const char *body) {
    g_keys = (fxn_answer_t){rc, status, body, body == NULL ? 0u : strlen(body), 0};
}

size_t fxn_key_fetches(void) {
    return g_key_fetches;
}

const fxn_seen_t *fxn_key_seen(void) {
    return &g_key_seen;
}

void fxn_during_exchange(void (*during)(void *ctx), void *ctx) {
    g_during = during;
    g_during_ctx = ctx;
}

void fxn_script(const fxn_answer_t *answers, size_t n) {
    fxn_reset_https();
    g_n_script = answers == NULL ? 0u : n < FXN_SCRIPT_MAX ? n : FXN_SCRIPT_MAX;
    if (g_n_script > 0) {
        memcpy(g_script, answers, g_n_script * sizeof answers[0]);
    }
}

void fxn_script_retry_after(size_t answer, uint32_t seconds) {
    if (answer < FXN_SCRIPT_MAX) {
        g_retry_after[answer] = seconds;
    }
}

size_t fxn_calls(void) {
    return g_calls;
}

bool fxn_overcalled(void) {
    return g_overcalled;
}

const fxn_seen_t *fxn_seen(size_t i) {
    return i < FXN_SCRIPT_MAX ? &g_seen[i] : NULL;
}

static void copy(char *dst, size_t cap, core_str_t src) {
    size_t n = src.len < cap - 1u ? src.len : cap - 1u;
    memset(dst, 0, cap);
    if (src.ptr != NULL) {
        memcpy(dst, src.ptr, n);
    }
}

static bool is_bearer(core_str_t authorization) {
    return authorization.ptr != NULL && authorization.len > FXN_BEARER_BYTES &&
           memcmp(authorization.ptr, k_bearer, FXN_BEARER_BYTES) == 0;
}

static void remember(fxn_seen_t *s, const club_request_t *request, uint64_t deadline_ms) {
    copy(s->method, sizeof s->method, request->method);
    copy(s->host, sizeof s->host, request->host);
    copy(s->path, sizeof s->path, request->path);
    copy(s->content_type, sizeof s->content_type, request->content_type);
    copy(s->authorization, sizeof s->authorization, g_presence_only ? (core_str_t){NULL, 0} : request->authorization);
    copy(s->body, sizeof s->body, request->body);
    s->body_len = request->body.len;
    s->authorized = request->authorization.len > 0;
    s->bearer = is_bearer(request->authorization);
    s->authorization_at = request->authorization.ptr;
    s->authorization_len = request->authorization.len;
    s->body_at = request->body.ptr;
    s->deadline_ms = deadline_ms;
    s->now_ms = fx_mono().ops->now_ms(fx_mono().ctx);
}

static bool for_keys(const club_request_t *request) {
    return core_str_eq(request->host, core_str_from_cstr(fxa_issuer_host)) &&
           core_str_eq(request->path, (core_str_t){k_key_path, FXN_KEY_PATH_BYTES});
}

static app_https_rc_t give(const fxn_answer_t *a, char *body, size_t cap, app_https_answer_t *out) {
    fx_advance(a->takes_ms);
    if (a->rc != APP_HTTPS_OK) {
        return a->rc;
    }
    if (a->body_len > cap) {
        return APP_HTTPS_TOO_LARGE;
    }
    if (a->body_len > 0) {
        memcpy(body, a->body, a->body_len);
    }
    out->status = a->status;
    out->body_len = a->body_len;
    return APP_HTTPS_OK;
}

static app_https_rc_t answer(void *ctx, const club_request_t *request, uint64_t deadline_ms, char *body,
                             size_t cap, app_https_answer_t *out) {
    const fxn_answer_t *a;
    (void)ctx;
    if (g_during != NULL) {
        g_during(g_during_ctx);
    }
    if (for_keys(request)) {
        remember(&g_key_seen, request, deadline_ms);
        g_key_fetches++;
        return give(&g_keys, body, cap, out);
    }
    if (g_calls >= g_n_script) {
        g_overcalled = true;
        g_calls++;
        return APP_HTTPS_UNREACHABLE;
    }
    a = &g_script[g_calls];
    out->retry_after_s = g_retry_after[g_calls];
    remember(&g_seen[g_calls], request, deadline_ms);
    g_calls++;
    return give(a, body, cap, out);
}

bool fxn_take_keys(app_t *a) {
    size_t before = g_key_fetches;
    for (size_t i = 0; i < APP_ADAPTERS_MAX && app_net_pending(a); i++) {
        if (app_net_turn(a, fx_mono(), fx_wall()) != APP_OK) {
            return false;
        }
    }
    return g_key_fetches > before && !app_net_pending(a);
}

app_https_t fxn_https(void) {
    return (app_https_t){NULL, answer};
}

size_t fxn_page_body(char *out, size_t cap, uint32_t first_id, uint32_t n, uint32_t next_page) {
    core_buf_t b;
    if (!core_buf_init(&b, out, cap)) {
        return 0;
    }
    for (uint32_t i = 0; i < n; i++) {
        core_buf_put_u64(&b, first_id + i);
        core_buf_put_char(&b, ' ');
        core_buf_put_u64(&b, 1000u + first_id + i);
        core_buf_put_char(&b, '\n');
    }
    if (next_page > 0) {
        core_buf_put_str(&b, core_str_from_cstr("more "));
        core_buf_put_u64(&b, next_page);
        core_buf_put_char(&b, '\n');
    }
    return core_buf_overflow(&b) ? 0 : core_buf_len(&b);
}
