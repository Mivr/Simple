#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"
#include "systems/club/calendar/cal/cal.h"
#include "systems/club/root/app/app.h"
#include "systems/club/root/app/tests/appfx.h"

enum { FX_FILES = 8, FX_DATA = 1 << 20, FX_STORE = FX_DATA + (1 << 16), FX_RECORDS = 256, FX_JSON = 1 << 18 };
enum { FX_COPY = 1 << 16, FX_RAW = 1 << 14, FX_HEADER = 1 << 13, FX_CALL = 1 << 12 };
enum { FX_CREDENTIALS_FILES = 2, FX_CREDENTIALS_DATA = 1 << 15, FX_CREDENTIALS_STORE = 1 << 17 };

static const char fx_credentials_name[] = "credentials";
static const char fx_access_issuer_line[] = "ACCESS_ISSUER=https://club-team.example.net\n";
static const char fx_access_audience_line[] = "ACCESS_AUDIENCE=0f1e2d3c4b5a69788796a5b4c3d2e1f0\n";

static const char fx_default_caller[] = "ana@example.com";

static const int64_t fx_now_default = 1798761600;

static _Alignas(16) unsigned char g_store[FX_STORE];
static simfs_t g_sim;
static simclock_t g_clock;
static ev_t g_records[FX_RECORDS];
static size_t g_n_records;
static _Alignas(64) unsigned char g_json_mem[FX_JSON];
static core_arena_t g_json;
static char g_copy[2][FX_COPY];
static char g_raw[FX_RAW];
static char g_header[FX_HEADER];
static _Alignas(8) unsigned char g_log_io[DLOG_REC_BYTES * 8];
static _Alignas(16) unsigned char g_credentials_store[FX_CREDENTIALS_STORE];
static simfs_t g_credentials_sim;
static char g_credentials[APP_CREDENTIALS_BYTES];
static char g_credentials_why[256];
static dlog_t g_reader;

int64_t fx_now(void) {
    return fx_now_default;
}

bool fx_start(void) {
    size_t need = simfs_storage_bytes(FX_FILES, FX_DATA);
    g_n_records = 0;
    simclock_init(&g_clock, 1);
    simclock_wall_set(&g_clock, fx_now_default, 0);
    return need != 0 && need <= sizeof g_store && simfs_init(&g_sim, g_store, need, FX_FILES, FX_DATA);
}

bool fx_credentials(app_t *a, const char *text) {
    size_t need = simfs_storage_bytes(FX_CREDENTIALS_FILES, FX_CREDENTIALS_DATA);
    core_str_t name = {fx_credentials_name, sizeof fx_credentials_name - 1u};
    ports_kfs_t fs;
    core_buf_t why;
    if (need == 0 || need > sizeof g_credentials_store ||
        !simfs_init(&g_credentials_sim, g_credentials_store, need, FX_CREDENTIALS_FILES, FX_CREDENTIALS_DATA)) {
        return false;
    }
    fs = simfs_port(&g_credentials_sim);
    return fs.ops->replace(fs.ctx, name, text, strlen(text), 0600) == PORTS_KFS_OK &&
           core_buf_init(&why, g_credentials_why, sizeof g_credentials_why) &&
           app_load_credentials(a, fs, name, &why) == APP_OK;
}

bool fx_credentials_with_access(app_t *a, const char *mode, const char *extra) {
    core_buf_t b;
    if (!core_buf_init(&b, g_credentials, sizeof g_credentials)) {
        return false;
    }
    if (mode != NULL) {
        core_buf_put_str(&b, core_str_from_cstr("ACCESS_MODE="));
        core_buf_put_str(&b, core_str_from_cstr(mode));
        core_buf_put_char(&b, '\n');
    }
    core_buf_put_str(&b, core_str_from_cstr(fx_access_issuer_line));
    core_buf_put_str(&b, core_str_from_cstr(fx_access_audience_line));
    core_buf_put_str(&b, core_str_from_cstr(extra));
    return !core_buf_overflow(&b) && fx_credentials(a, core_buf_cstr(&b));
}

bool fx_access_log(app_t *a) {
    return fx_credentials_with_access(a, "log", "");
}

ports_kfs_t fx_fs(void) {
    return simfs_port(&g_sim);
}

ports_wall_t fx_wall(void) {
    return simclock_wall_port(&g_clock);
}

ports_wall_t fx_unsynced_wall(void) {
    return simclock_wall_port(NULL);
}

ports_clock_t fx_mono(void) {
    return simclock_port(&g_clock);
}

uint64_t fx_mono_now(void) {
    ports_clock_t c = fx_mono();
    return c.ops->now_ms(c.ctx);
}

void fx_advance(uint64_t ms) {
    simclock_advance(&g_clock, ms);
}

void fx_unsync(void) {
    uint64_t now = fx_mono_now();
    simclock_init(&g_clock, now);
}

void fx_set_now(int64_t utc_sec) {
    simclock_wall_set(&g_clock, utc_sec, 0);
}

bool fx_arm(simfs_fault_kind_t kind, uint64_t arg) {
    simfs_fault_t f = {kind, arg};
    return simfs_fault(&g_sim, &f);
}

uint64_t fx_fsyncs(void) {
    return simfs_fsyncs(&g_sim);
}

uint64_t fx_file_size(core_str_t name) {
    ports_kfs_t fs = fx_fs();
    size_t n = 0;
    ports_kfs_err_t e = fs.ops->read_all(fs.ctx, name, NULL, 0, &n);
    return e == PORTS_KFS_OK || e == PORTS_KFS_E_TOO_BIG ? n : UINT64_MAX;
}

bool fx_write_raw(const char *name, const void *p, size_t n) {
    ports_kfs_t fs = fx_fs();
    return fs.ops->replace(fs.ctx, core_str_from_cstr(name), p, n, 0600) == PORTS_KFS_OK;
}

static const ev_type_t *row(uint16_t id) {
    for (size_t i = 0; i < cal_n_types; i++) {
        if (cal_types[i].id == id) {
            return &cal_types[i];
        }
    }
    return NULL;
}

void fx_push(const ev_t *e) {
    if (g_n_records < FX_RECORDS) {
        g_records[g_n_records++] = *e;
    }
}

static void add(uint16_t type, const void *payload, size_t n) {
    ev_t e;
    memset(&e, 0, sizeof e);
    if (ev_put(&e, row(type), payload, n)) {
        fx_push(&e);
    }
}

static void copy_text(char *dst, size_t cap, const char *src) {
    size_t n = strlen(src);
    memset(dst, 0, cap);
    memcpy(dst, src, n < cap ? n : cap);
}

static void set_id(uint8_t *id, unsigned n) {
    memset(id, 0, 16);
    id[0] = 0xA5;
    id[14] = (uint8_t)(n >> 8);
    id[15] = (uint8_t)n;
}

void fx_clear(void) {
    g_n_records = 0;
}

void fx_brand(uint8_t brand, const char *name, const char *url_base) {
    cal_brand_t b;
    memset(&b, 0, sizeof b);
    b.brand = brand;
    copy_text(b.name, sizeof b.name, name);
    copy_text(b.url_base, sizeof b.url_base, url_base);
    add(CAL_PUT_BRAND, &b, sizeof b);
}

static void put_text(uint16_t type, unsigned n, const char *text) {
    cal_event_text_t t;
    set_id(t.id, n);
    copy_text(t.text, sizeof t.text, text);
    add(type, &t, sizeof t);
}

void fx_event(unsigned n, int64_t start, int64_t end, uint8_t brand, const char *name) {
    cal_event_core_t c;
    memset(&c, 0, sizeof c);
    set_id(c.id, n);
    c.start_utc = start;
    c.end_utc = end;
    c.brand = brand;
    c.status = 1;
    c.kind = 1;
    add(CAL_PUT_EVENT, &c, sizeof c);
    put_text(CAL_PUT_NAME, n, name);
    put_text(CAL_PUT_SLUG, n, "invented-slug");
}

void fx_bad_event(unsigned n) {
    cal_event_core_t c;
    memset(&c, 0, sizeof c);
    set_id(c.id, n);
    c.start_utc = fx_now_default + 7200;
    c.end_utc = fx_now_default;
    c.brand = 1;
    c.status = 1;
    add(CAL_PUT_EVENT, &c, sizeof c);
}

void fx_drop(unsigned n) {
    cal_event_id_t d;
    set_id(d.id, n);
    add(CAL_DROP_EVENT, &d, sizeof d);
}

void fx_fact_record(void) {
    cal_event_id_t d;
    set_id(d.id, 1);
    add(CAL_EVENT_REMOVED, &d, sizeof d);
}

const void *fx_records(size_t *len) {
    *len = g_n_records * sizeof(ev_t);
    return g_records;
}

size_t fx_n_records(void) {
    return g_n_records;
}

bool fx_write_records(const char *name) {
    return fx_write_raw(name, g_records, g_n_records * sizeof(ev_t));
}

core_str_t fx_serve(app_t *a, const char *raw, size_t len, bool peer_done, app_serve_t *kind) {
    core_str_t reply = {NULL, 0};
    char *inbox = app_inbox(a);
    if (inbox == NULL || len > APP_INBOX_CAP) {
        *kind = APP_REFUSE;
        return reply;
    }
    memcpy(inbox, raw, len);
    *kind = app_serve(a, len, peer_done, fx_wall(), &reply);
    return reply;
}

const char *fx_post(const char *headers, const char *body) {
    core_buf_t b;
    if (!core_buf_init(&b, g_raw, sizeof g_raw)) {
        return "";
    }
    core_buf_put_str(&b, core_str_from_cstr("POST /mcp HTTP/1.1\r\nHost: localhost\r\n"));
    core_buf_put_str(&b, core_str_from_cstr(headers));
    core_buf_put_str(&b, core_str_from_cstr("Content-Length: "));
    core_buf_put_u64(&b, strlen(body));
    core_buf_put_str(&b, core_str_from_cstr("\r\n\r\n"));
    core_buf_put_str(&b, core_str_from_cstr(body));
    return core_buf_overflow(&b) ? "" : core_buf_cstr(&b);
}

const char *fx_caller(const char *email) {
    static char payload[512];
    core_buf_t p, h;
    if (!core_buf_init(&p, payload, sizeof payload) || !core_buf_init(&h, g_header, sizeof g_header)) {
        return "";
    }
    core_buf_put_str(&p, core_str_from_cstr("{\"email\":\""));
    core_buf_put_str(&p, core_str_from_cstr(email));
    core_buf_put_str(&p, core_str_from_cstr("\",\"iss\":\"https://team.example.com\"}"));
    core_buf_put_str(&h, core_str_from_cstr("Cf-Access-Jwt-Assertion: "));
    core_buf_put_str(&h, core_str_from_cstr(fx_jwt(core_buf_cstr(&p))));
    core_buf_put_str(&h, core_str_from_cstr("\r\n"));
    return core_buf_overflow(&p) || core_buf_overflow(&h) ? "" : core_buf_cstr(&h);
}

core_str_t fx_call(app_t *a, const char *headers, const char *tool, const char *arguments, app_serve_t *kind) {
    static char body[FX_CALL];
    core_buf_t b;
    const char *raw;
    if (!core_buf_init(&b, body, sizeof body)) {
        return (core_str_t){NULL, 0};
    }
    core_buf_put_str(&b, core_str_from_cstr("{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\",\"params\":{"
                                            "\"name\":\""));
    core_buf_put_str(&b, core_str_from_cstr(tool));
    core_buf_put_str(&b, core_str_from_cstr("\",\"arguments\":"));
    core_buf_put_str(&b, core_str_from_cstr(arguments));
    core_buf_put_str(&b, core_str_from_cstr("}}"));
    raw = fx_post(headers, core_buf_cstr(&b));
    return fx_serve(a, raw, strlen(raw), false, kind);
}

core_str_t fx_call_as(app_t *a, const char *email, const char *tool, const char *arguments) {
    app_serve_t kind;
    return fx_call(a, fx_caller(email), tool, arguments, &kind);
}

static const char *with_action(const char *action, const char *arguments) {
    static char joined[FX_CALL];
    core_buf_t buffer;
    const char *rest = arguments[0] == '{' ? arguments + 1 : arguments;
    if (!core_buf_init(&buffer, joined, sizeof joined)) {
        return "";
    }
    core_buf_put_str(&buffer, core_str_from_cstr("{\"action\":\""));
    core_buf_put_str(&buffer, core_str_from_cstr(action));
    core_buf_put_str(&buffer, core_str_from_cstr(rest[0] == '}' ? "\"" : "\","));
    core_buf_put_str(&buffer, core_str_from_cstr(rest));
    return core_buf_overflow(&buffer) ? "" : core_buf_cstr(&buffer);
}

core_str_t fx_act(app_t *a, const char *headers, const char *family, const char *action, const char *arguments,
                  app_serve_t *kind) {
    return fx_call(a, headers, family, with_action(action, arguments), kind);
}

core_str_t fx_act_as(app_t *a, const char *email, const char *family, const char *action, const char *arguments) {
    app_serve_t kind;
    return fx_act(a, fx_caller(email), family, action, arguments, &kind);
}

core_str_t fx_list_with(app_t *a, const char *arguments) {
    return fx_act_as(a, fx_default_caller, "calendar", "upcoming", arguments);
}

core_str_t fx_list(app_t *a) {
    return fx_list_with(a, "{}");
}

core_str_t fx_keep(core_str_t s, unsigned slot) {
    size_t n = s.len < FX_COPY ? s.len : FX_COPY;
    if (slot > 1 || s.ptr == NULL) {
        return (core_str_t){NULL, 0};
    }
    memcpy(g_copy[slot], s.ptr, n);
    return (core_str_t){g_copy[slot], n};
}

unsigned fx_status(core_str_t response) {
    unsigned status = 0;
    if (response.len < 12 || memcmp(response.ptr, "HTTP/1.1 ", 9) != 0) {
        return 0;
    }
    for (size_t i = 9; i < 12; i++) {
        status = status * 10u + (unsigned)(response.ptr[i] - '0');
    }
    return status;
}

static core_str_t body_of(core_str_t response) {
    for (size_t i = 0; i + 4 <= response.len; i++) {
        if (memcmp(response.ptr + i, "\r\n\r\n", 4) == 0) {
            return (core_str_t){response.ptr + i + 4, response.len - i - 4};
        }
    }
    return (core_str_t){NULL, 0};
}

const json_value_t *fx_json_body(core_str_t response) {
    const json_value_t *root = NULL;
    if (!core_arena_init(&g_json, g_json_mem, sizeof g_json_mem) ||
        json_parse(&g_json, body_of(response), NULL, &root, NULL) != JSON_OK) {
        return NULL;
    }
    return root;
}

const json_value_t *fx_at(const json_value_t *v, const char *key) {
    return json_obj_get(v, core_str_from_cstr(key));
}

bool fx_str_is(const json_value_t *v, const char *want) {
    core_str_t s;
    return json_get_str(v, &s) && core_str_eq(s, core_str_from_cstr(want));
}

core_str_t fx_tool_text(core_str_t response) {
    const json_value_t *text = fx_at(json_at(fx_at(fx_at(fx_json_body(response), "result"), "content"), 0), "text");
    core_str_t s = {NULL, 0};
    return json_get_str(text, &s) ? s : (core_str_t){NULL, 0};
}

bool fx_tool_error(core_str_t response) {
    bool error = false;
    return json_get_bool(fx_at(fx_at(fx_json_body(response), "result"), "isError"), &error) && error;
}

bool fx_text_is(core_str_t response, const char *want) {
    core_str_t text = fx_tool_text(response);
    return text.ptr != NULL && core_str_eq(text, core_str_from_cstr(want));
}

bool fx_text_starts(core_str_t response, const char *want) {
    core_str_t text = fx_tool_text(response);
    return text.ptr != NULL && core_str_starts_with(text, core_str_from_cstr(want));
}

const json_value_t *fx_tool_result(core_str_t response) {
    core_str_t s = fx_tool_text(response);
    const json_value_t *root = NULL;
    if (s.ptr == NULL || json_parse(&g_json, s, NULL, &root, NULL) != JSON_OK) {
        return NULL;
    }
    return root;
}

int64_t fx_count(core_str_t response) {
    int64_t count = -1;
    return json_get_i64(fx_at(fx_tool_result(response), "count"), &count) ? count : -1;
}

bool fx_lists(core_str_t response, size_t i, const char *name) {
    return fx_str_is(fx_at(json_at(fx_at(fx_tool_result(response), "events"), i), "name"), name);
}

typedef struct {
    ev_t *out;
    size_t cap;
    size_t n;
} fx_seen_t;

static bool seen(void *ctx, const ev_t *e) {
    fx_seen_t *s = ctx;
    if (s->n < s->cap) {
        s->out[s->n] = *e;
    }
    s->n++;
    return true;
}

size_t fx_read_log(ev_t *out, size_t cap) {
    fx_seen_t s = {out, cap, 0};
    uint64_t n = 0, torn = 0;
    if (dlog_open(&g_reader, fx_fs(), app_log_name(), 1, g_log_io, sizeof g_log_io, seen, &s, &n, &torn) != DLOG_OK) {
        return SIZE_MAX;
    }
    return s.n;
}
