#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/calendar/caltool/caltool.h"

enum { TEXT_CAP = 16384, ARENA_CAP = 262144 };

static cal_slice_t g_slice;
static caltool_ctx_t g_ctx;
static char g_text[TEXT_CAP];
static core_buf_t g_buf;
static char g_arena_mem[ARENA_CAP];
static core_arena_t g_arena;
static char g_args_mem[4096];
static core_arena_t g_args_arena;

static void fold_event(uint16_t type, const void *payload, size_t n) {
    static const ev_type_t *rows[CAL_BRAND_SET + 1];
    ev_t e;
    size_t i;
    if (rows[type] == NULL) {
        for (i = 0; i < cal_n_types; i++) {
            if (cal_types[i].id == type) rows[type] = &cal_types[i];
        }
    }
    memset(&e, 0, sizeof e);
    ev_put(&e, rows[type], payload, n);
    cal_fold(&g_slice, &e);
}

static void copy_padded(char *dst, size_t cap, const char *src, size_t n) {
    memset(dst, 0, cap);
    memcpy(dst, src, n < cap ? n : cap);
}

void ctfx_reset(void) {
    memset(&g_slice, 0, sizeof g_slice);
    g_ctx.cal = &g_slice;
    g_ctx.now_utc = 0;
}

void ctfx_set_brand(uint8_t brand, const char *name, const char *url_base) {
    cal_brand_t b;
    memset(&b, 0, sizeof b);
    b.brand = brand;
    copy_padded(b.name, sizeof b.name, name, strlen(name));
    copy_padded(b.url_base, sizeof b.url_base, url_base, strlen(url_base));
    fold_event(CAL_BRAND_SET, &b, sizeof b);
}

cal_event_core_t ctfx_core(unsigned n, int64_t start, int64_t end, uint8_t brand) {
    cal_event_core_t c;
    memset(&c, 0, sizeof c);
    c.id[0] = 0xC7;
    c.id[14] = (uint8_t)(n >> 8);
    c.id[15] = (uint8_t)n;
    c.start_utc = start;
    c.end_utc = end;
    c.brand = brand;
    c.status = 1;
    c.kind = 1;
    return c;
}

static void put_text(uint16_t type, const cal_event_core_t *c, const char *text, size_t n) {
    cal_event_text_t t;
    memcpy(t.id, c->id, sizeof t.id);
    copy_padded(t.text, sizeof t.text, text, n);
    fold_event(type, &t, sizeof t);
}

void ctfx_put(const cal_event_core_t *c, const char *name, size_t name_len, const char *slug) {
    fold_event(CAL_EVENT_SET, c, sizeof *c);
    put_text(CAL_EVENT_NAMED, c, name, name_len);
    put_text(CAL_EVENT_SLUGGED, c, slug, strlen(slug));
}

void ctfx_add(unsigned n, int64_t start, int64_t end, uint8_t brand, const char *name, const char *slug) {
    cal_event_core_t c = ctfx_core(n, start, end, brand);
    ctfx_put(&c, name, strlen(name), slug);
}

void ctfx_set_now(int64_t now_utc) {
    g_ctx.now_utc = now_utc;
}

bool ctfx_call(const char *args_json, size_t text_cap, bool *is_error) {
    const json_value_t *args = NULL;
    core_str_t in;
    core_arena_init(&g_args_arena, g_args_mem, sizeof g_args_mem);
    if (args_json != NULL) {
        in = core_str_from_cstr(args_json);
        if (json_parse(&g_args_arena, in, NULL, &args, NULL) != JSON_OK) return false;
    }
    core_buf_init(&g_buf, g_text, text_cap < TEXT_CAP ? text_cap : TEXT_CAP);
    return caltool_tools[0].call(&g_ctx, args, &g_buf, is_error);
}

bool ctfx_call_ctx(void *ctx, bool *is_error) {
    core_buf_init(&g_buf, g_text, TEXT_CAP);
    return caltool_tools[0].call(ctx, NULL, &g_buf, is_error);
}

const char *ctfx_text(void) {
    return core_buf_cstr(&g_buf);
}

const json_value_t *ctfx_result(void) {
    const json_value_t *root = NULL;
    core_arena_init(&g_arena, g_arena_mem, sizeof g_arena_mem);
    if (json_parse(&g_arena, core_buf_str(&g_buf), NULL, &root, NULL) != JSON_OK) return NULL;
    return root;
}

const json_value_t *ctfx_member(const json_value_t *obj, const char *key) {
    return json_obj_get(obj, core_str_from_cstr(key));
}

bool ctfx_member_is(const json_value_t *obj, const char *key, const char *expected) {
    core_str_t s;
    if (!json_get_str(ctfx_member(obj, key), &s)) return false;
    return core_str_eq(s, core_str_from_cstr(expected));
}

bool ctfx_member_is_bytes(const json_value_t *obj, const char *key, const char *expected, size_t n) {
    core_str_t s;
    if (!json_get_str(ctfx_member(obj, key), &s)) return false;
    return s.len == n && memcmp(s.ptr, expected, n) == 0;
}

int64_t ctfx_member_int(const json_value_t *obj, const char *key) {
    int64_t v = -1;
    json_get_i64(ctfx_member(obj, key), &v);
    return v;
}

bool ctfx_member_bool(const json_value_t *obj, const char *key) {
    bool v = false;
    json_get_bool(ctfx_member(obj, key), &v);
    return v;
}

const cal_slice_t *ctfx_slice(void) {
    return &g_slice;
}
