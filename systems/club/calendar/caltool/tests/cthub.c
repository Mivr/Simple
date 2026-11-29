#include "systems/club/calendar/caltool/tests/cthub.h"

#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"

enum { HUB_MEM = 98304, ARGS_MEM = 65536, FACTS_CAP = 16, LOG_CAP = 16 };

static hub_t g_hub;
static _Alignas(64) unsigned char g_mem[HUB_MEM];
static ev_t g_logged[LOG_CAP], g_signals[LOG_CAP], g_facts[FACTS_CAP];
static hub_memlog_t g_log = {g_logged, LOG_CAP, 0, g_signals, LOG_CAP, 0, 0};
static hub_sink_t g_sink;
static club_call_t g_call;
static club_env_t g_env;
static caltool_bound_t g_bound;
static char g_text[CTH_TEXT_CAP];
static core_buf_t g_buf;
static char g_args_mem[ARGS_MEM];
static core_arena_t g_args_arena;
static const club_module_t *const k_modules[] = {&cal_module};

static void copy_padded(char *dst, size_t cap, const char *src, size_t n) {
    memset(dst, 0, cap);
    memcpy(dst, src, n < cap ? n : cap);
}

static bool make(ev_t *e, uint16_t type, const void *payload, size_t n) {
    memset(e, 0, sizeof *e);
    return ev_put(e, hub_type(&g_hub, type), payload, n);
}

static bool none_rejected(size_t n) {
    size_t i;
    for (i = 0; i < n; i++) {
        if (g_facts[i].h.type == CAL_REJECTED) return false;
    }
    return true;
}

bool cth_open(void) {
    memset(&g_bound, 0, sizeof g_bound);
    g_call = (club_call_t){7, 0};
    g_sink = (hub_sink_t){&g_hub, hub_memlog_out(&g_log)};
    if (hub_open(&g_hub, k_modules, 1, g_mem, sizeof g_mem, NULL) != HUB_OK) return false;
    g_env = (club_env_t){hub_slices(&g_hub), hub_sink(&g_sink), &g_call};
    return cth_bind();
}

bool cth_bind(void) {
    return caltool_toolset.bind(&g_bound, &g_env);
}

bool cth_submit(uint16_t type, const void *payload, size_t n) {
    ev_t e;
    size_t produced = 0;
    g_log.n_facts = 0;
    if (!make(&e, type, payload, n)) return false;
    if (club_submit(&g_env, &e, g_facts, FACTS_CAP, &produced) != CLUB_SUBMIT_OK) return false;
    return none_rejected(produced);
}

bool cth_replay(uint16_t type, const void *payload, size_t n) {
    ev_t e;
    return make(&e, type, payload, n) && hub_replay(&g_hub, &e) == HUB_OK;
}

void cth_id(uint8_t id[CLUB_ID_BYTES], uint8_t tag, unsigned n) {
    memset(id, 0, CLUB_ID_BYTES);
    id[0] = tag;
    id[14] = (uint8_t)(n >> 8);
    id[15] = (uint8_t)n;
}

bool cth_brand(uint8_t brand, const char *name) {
    cal_brand_t b;
    memset(&b, 0, sizeof b);
    b.brand = brand;
    copy_padded(b.name, sizeof b.name, name, strlen(name));
    return cth_submit(CAL_PUT_BRAND, &b, sizeof b);
}

bool cth_event(const cth_event_t *e) {
    cal_event_core_t c;
    memset(&c, 0, sizeof c);
    cth_id(c.id, CTH_EVENT_TAG, e->n);
    c.start_utc = e->start_utc;
    c.end_utc = e->end_utc;
    c.brand = e->brand;
    c.extra_brands = e->extra_brands;
    c.status = e->status;
    c.kind = 1;
    return cth_submit(CAL_PUT_EVENT, &c, sizeof c);
}

bool cth_name(unsigned n, const char *name, size_t len) {
    cal_event_text_t t;
    cth_id(t.id, CTH_EVENT_TAG, n);
    copy_padded(t.text, sizeof t.text, name, len);
    return cth_submit(CAL_PUT_NAME, &t, sizeof t);
}

bool cth_published(unsigned n, int64_t start_utc, int64_t end_utc, const char *name) {
    cth_event_t e = {n, start_utc, end_utc, 1, 0, 1};
    return cth_event(&e) && cth_name(n, name, strlen(name));
}

bool cth_series(unsigned s, const char *name) {
    cal_series_t x;
    cth_id(x.id, CTH_SERIES_TAG, s);
    copy_padded(x.name, sizeof x.name, name, strlen(name));
    return cth_submit(CAL_PUT_SERIES, &x, sizeof x);
}

bool cth_in_series(unsigned n, unsigned s) {
    cal_event_series_t x;
    cth_id(x.id, CTH_EVENT_TAG, n);
    cth_id(x.series, CTH_SERIES_TAG, s);
    return cth_submit(CAL_PUT_EVENT_SERIES, &x, sizeof x);
}

void cth_set_now(int64_t now_utc) {
    g_call.now_utc = now_utc;
}

static bool parse_args(const char *args_json, const json_value_t **args) {
    *args = NULL;
    core_arena_init(&g_args_arena, g_args_mem, sizeof g_args_mem);
    if (args_json == NULL) return true;
    return json_parse(&g_args_arena, core_str_from_cstr(args_json), NULL, args, NULL) == JSON_OK;
}

bool cth_call(size_t tool, const char *args_json, size_t text_cap, bool *is_error) {
    const json_value_t *args;
    if (!parse_args(args_json, &args)) return false;
    core_buf_init(&g_buf, g_text, text_cap < CTH_TEXT_CAP ? text_cap : CTH_TEXT_CAP);
    return caltool_toolset.tools[tool].call(&g_bound, args, &g_buf, is_error);
}

bool cth_call_ctx(size_t tool, void *ctx, const char *args_json, bool *is_error) {
    const json_value_t *args;
    if (!parse_args(args_json, &args)) return false;
    core_buf_init(&g_buf, g_text, CTH_TEXT_CAP);
    return caltool_toolset.tools[tool].call(ctx, args, &g_buf, is_error);
}

const char *cth_text(void) {
    return core_buf_cstr(&g_buf);
}

size_t cth_text_len(void) {
    return core_buf_len(&g_buf);
}

const cal_slice_t *cth_slice(void) {
    return hub_slice(&g_hub, CLUB_SLICE_CALENDAR);
}

caltool_bound_t *cth_bound(void) {
    return &g_bound;
}

club_env_t *cth_env(void) {
    return &g_env;
}

club_call_t *cth_call_info(void) {
    return &g_call;
}
