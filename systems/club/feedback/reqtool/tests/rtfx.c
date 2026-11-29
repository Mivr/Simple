#include "systems/club/feedback/reqtool/tests/rtfx.h"

#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"

enum {
    SLICE_ROOM = 64,
    MEMORY_BYTES = sizeof(people_slice_t) + sizeof(requests_slice_t) + sizeof(requests_bodies_t) +
                   sizeof(requests_comments_t) + sizeof(requests_history_t) + 5 * SLICE_ROOM,
    ARGS_BYTES = 65536,
    ARENA_BYTES = 262144,
    SCRAP_BYTES = 16384,
    SCRAPS = 16,
    EXPECT_BYTES = 65536,
    NO_SLICE = 0xFF
};

typedef struct {
    hub_t hub;
    hub_sink_t hub_sink;
    club_sink_t inner;
    club_env_t env;
    club_call_t call;
    reqtool_ctx_t ctx;
    reqtool_ctx_t scratch_ctx;
    ev_t kept[RTFX_KEPT_FACTS];
    size_t n_facts;
    size_t mark;
    size_t submits;
    size_t fail_at;
    uint8_t hidden;
    core_buf_t text;
    bool is_error;
    char text_bytes[RTFX_TEXT_CAP];
    core_buf_t args;
    char args_bytes[ARGS_BYTES];
    bool args_first;
    char arena_bytes[ARENA_BYTES];
    char scraps[SCRAPS][SCRAP_BYTES];
    size_t next_scrap;
    core_buf_t expect;
    char expect_bytes[EXPECT_BYTES];
} fixture_t;

static fixture_t g_fx;
static _Alignas(64) unsigned char g_memory[MEMORY_BYTES];
static const club_module_t *const g_modules[] = {&people_module, &requests_module};

static bool keep_facts(void *ctx, const ev_t *facts, size_t count) {
    size_t at;
    (void)ctx;
    for (at = 0; at < count; at++) {
        if (g_fx.n_facts < RTFX_KEPT_FACTS) g_fx.kept[g_fx.n_facts] = facts[at];
        g_fx.n_facts++;
    }
    return true;
}

static void drop_signal(void *ctx, const ev_t *signal) {
    (void)ctx;
    (void)signal;
}

static club_submit_rc_t counted_submit(void *ctx, const ev_t *command, ev_t *facts, size_t cap, size_t *n_facts) {
    (void)ctx;
    g_fx.submits++;
    if (g_fx.submits == g_fx.fail_at) {
        if (n_facts != NULL) *n_facts = 0;
        return CLUB_SUBMIT_FAILED;
    }
    return g_fx.inner.submit(g_fx.inner.ctx, command, facts, cap, n_facts);
}

static const void *visible_slice(void *ctx, uint8_t slice) {
    (void)ctx;
    if (slice == g_fx.hidden) return NULL;
    return hub_slice(&g_fx.hub, slice);
}

static bool open_hub(uint8_t hidden) {
    memset(&g_fx, 0, sizeof g_fx);
    g_fx.hidden = hidden;
    if (hub_memory_bytes(g_modules, 2) > sizeof g_memory) return false;
    if (hub_open(&g_fx.hub, g_modules, 2, g_memory, sizeof g_memory, NULL) != HUB_OK) return false;
    g_fx.hub_sink = (hub_sink_t){&g_fx.hub, {&g_fx, keep_facts, drop_signal}};
    g_fx.inner = hub_sink(&g_fx.hub_sink);
    g_fx.env.slices = (club_slices_t){&g_fx, visible_slice};
    g_fx.env.sink = (club_sink_t){&g_fx, counted_submit};
    g_fx.env.call = &g_fx.call;
    g_fx.call.now_utc = RTFX_NOW;
    return true;
}

bool rtfx_open(void) {
    return open_hub(NO_SLICE) && reqtool_toolset.bind(&g_fx.ctx, &g_fx.env);
}

bool rtfx_open_without(uint8_t missing_slice) {
    return open_hub(missing_slice) && reqtool_toolset.bind(&g_fx.scratch_ctx, &g_fx.env);
}

uint32_t rtfx_add_person(const char *name, const char *email) {
    ev_t command, facts[2];
    size_t produced = 0;
    memset(&command, 0, sizeof command);
    if (!people_make_add(&command, core_str_from_cstr(email), core_str_from_cstr(name))) return 0;
    if (g_fx.inner.submit(g_fx.inner.ctx, &command, facts, 2, &produced) != CLUB_SUBMIT_OK) return 0;
    return people_count(hub_slice(&g_fx.hub, CLUB_SLICE_PEOPLE));
}

void rtfx_as(uint32_t person, int64_t now_utc) {
    g_fx.call.person = person;
    g_fx.call.now_utc = now_utc;
}

void rtfx_fail_submit(size_t nth) {
    g_fx.fail_at = nth == 0 ? 0 : g_fx.submits + nth;
}

size_t rtfx_submits(void) {
    return g_fx.submits;
}

static void put_escaped(core_buf_t *out, const char *value, size_t len) {
    static const char hex[] = "0123456789abcdef";
    size_t at;
    for (at = 0; at < len; at++) {
        unsigned char byte = (unsigned char)value[at];
        if (byte == '"' || byte == '\\') {
            core_buf_put_char(out, '\\');
            core_buf_put_char(out, (char)byte);
        } else if (byte < 0x20) {
            core_buf_put_str(out, core_str_from_cstr("\\u00"));
            core_buf_put_char(out, hex[byte >> 4]);
            core_buf_put_char(out, hex[byte & 15]);
        } else {
            core_buf_put_char(out, (char)byte);
        }
    }
}

void rtfx_args_begin(void) {
    core_buf_init(&g_fx.args, g_fx.args_bytes, sizeof g_fx.args_bytes);
    core_buf_put_char(&g_fx.args, '{');
    g_fx.args_first = true;
}

static void put_key(const char *key) {
    if (!g_fx.args_first) core_buf_put_char(&g_fx.args, ',');
    g_fx.args_first = false;
    core_buf_put_char(&g_fx.args, '"');
    put_escaped(&g_fx.args, key, strlen(key));
    core_buf_put_str(&g_fx.args, core_str_from_cstr("\":"));
}

void rtfx_args_text(const char *key, const char *value, size_t len) {
    put_key(key);
    core_buf_put_char(&g_fx.args, '"');
    put_escaped(&g_fx.args, value, len);
    core_buf_put_char(&g_fx.args, '"');
}

void rtfx_args_str(const char *key, const char *value) {
    rtfx_args_text(key, value, strlen(value));
}

void rtfx_args_number(const char *key, const char *number) {
    put_key(key);
    core_buf_put_str(&g_fx.args, core_str_from_cstr(number));
}

const char *rtfx_args_end(void) {
    core_buf_put_char(&g_fx.args, '}');
    return core_buf_overflow(&g_fx.args) ? NULL : core_buf_cstr(&g_fx.args);
}

bool rtfx_call_raw(size_t tool, const char *args_json, size_t text_cap) {
    const json_value_t *args = NULL;
    core_arena_t arena;
    core_arena_init(&arena, g_fx.arena_bytes, sizeof g_fx.arena_bytes);
    if (args_json != NULL &&
        json_parse(&arena, core_str_from_cstr(args_json), NULL, &args, NULL) != JSON_OK) {
        return false;
    }
    core_buf_init(&g_fx.text, g_fx.text_bytes, text_cap < RTFX_TEXT_CAP ? text_cap : RTFX_TEXT_CAP);
    g_fx.is_error = false;
    return reqtool_toolset.tools[tool].call(&g_fx.ctx, args, &g_fx.text, &g_fx.is_error);
}

bool rtfx_call_bytes(size_t tool, const char *json, size_t len) {
    const json_value_t *args = NULL;
    core_arena_t arena;
    core_arena_init(&arena, g_fx.arena_bytes, sizeof g_fx.arena_bytes);
    if (json_parse(&arena, (core_str_t){json, len}, NULL, &args, NULL) != JSON_OK) args = NULL;
    core_buf_init(&g_fx.text, g_fx.text_bytes, RTFX_TEXT_CAP);
    g_fx.is_error = false;
    return reqtool_toolset.tools[tool].call(&g_fx.ctx, args, &g_fx.text, &g_fx.is_error);
}

bool rtfx_call(size_t tool, const char *args_json) {
    return rtfx_call_raw(tool, args_json, RTFX_TEXT_CAP);
}

const char *rtfx_text(void) {
    return core_buf_cstr(&g_fx.text);
}

size_t rtfx_text_len(void) {
    return core_buf_len(&g_fx.text);
}

bool rtfx_is_error(void) {
    return g_fx.is_error;
}

void rtfx_mark(void) {
    g_fx.mark = g_fx.n_facts;
}

size_t rtfx_new_facts(void) {
    return g_fx.n_facts - g_fx.mark;
}

const ev_t *rtfx_new_fact(size_t index) {
    size_t at = g_fx.mark + index;
    return at < RTFX_KEPT_FACTS && at < g_fx.n_facts ? &g_fx.kept[at] : NULL;
}

uint16_t rtfx_new_fact_type(size_t index) {
    const ev_t *fact = rtfx_new_fact(index);
    return fact == NULL ? 0 : fact->h.type;
}

size_t rtfx_all_facts(void) {
    return g_fx.n_facts;
}

bool rtfx_command(uint16_t type, const void *payload, size_t bytes) {
    ev_t command, facts[2];
    size_t produced = 0;
    memset(&command, 0, sizeof command);
    if (!ev_put(&command, requests_row(type), payload, bytes)) return false;
    return g_fx.inner.submit(g_fx.inner.ctx, &command, facts, 2, &produced) == CLUB_SUBMIT_OK && produced == 1;
}

const reqtool_ctx_t *rtfx_ctx(void) {
    return &g_fx.ctx;
}

const club_env_t *rtfx_env(void) {
    return &g_fx.env;
}

reqtool_ctx_t *rtfx_bind_target(void) {
    return &g_fx.scratch_ctx;
}

static char *next_scrap(void) {
    char *scrap = g_fx.scraps[g_fx.next_scrap];
    g_fx.next_scrap = (g_fx.next_scrap + 1) % SCRAPS;
    return scrap;
}

const char *rtfx_repeat(const char *unit, size_t times) {
    char *scrap = next_scrap();
    size_t len = strlen(unit), at, used = 0;
    for (at = 0; at < times && used + len < SCRAP_BYTES; at++) {
        memcpy(scrap + used, unit, len);
        used += len;
    }
    scrap[used] = '\0';
    return scrap;
}

const char *rtfx_join(const char *first, const char *second) {
    char *scrap = next_scrap();
    size_t one = strlen(first), two = strlen(second);
    if (one + two >= SCRAP_BYTES) two = SCRAP_BYTES - 1 - one;
    memcpy(scrap, first, one);
    memcpy(scrap + one, second, two);
    scrap[one + two] = '\0';
    return scrap;
}

const char *rtfx_id(uint32_t id) {
    char *scrap = next_scrap();
    core_buf_t out;
    core_buf_init(&out, scrap, SCRAP_BYTES);
    core_buf_put_str(&out, core_str_from_cstr("R-"));
    core_buf_put_u64(&out, id);
    return scrap;
}

uint32_t rtfx_new_request(size_t tool, uint32_t person, int64_t at, const char *title, const char *body) {
    rtfx_as(person, at);
    rtfx_args_begin();
    rtfx_args_str("title", title);
    if (body != NULL) rtfx_args_str("body", body);
    if (!rtfx_call(tool, rtfx_args_end()) || rtfx_is_error()) return 0;
    return requests_count(g_fx.ctx.requests);
}

bool rtfx_move(uint32_t person, int64_t at, uint32_t id, const char *status, const char *note) {
    rtfx_as(person, at);
    rtfx_args_begin();
    rtfx_args_str("id", rtfx_id(id));
    rtfx_args_str("status", status);
    if (note != NULL) rtfx_args_str("note", note);
    return rtfx_call(REQTOOL_SET_REQUEST_STATUS, rtfx_args_end()) && !rtfx_is_error();
}

bool rtfx_comment(uint32_t person, int64_t at, uint32_t id, const char *text) {
    rtfx_as(person, at);
    rtfx_args_begin();
    rtfx_args_str("id", rtfx_id(id));
    rtfx_args_str("text", text);
    return rtfx_call(REQTOOL_COMMENT_ON_REQUEST, rtfx_args_end()) && !rtfx_is_error();
}

bool rtfx_call_id(size_t tool, uint32_t person, int64_t at, uint32_t id) {
    rtfx_as(person, at);
    rtfx_args_begin();
    rtfx_args_str("id", rtfx_id(id));
    return rtfx_call(tool, rtfx_args_end());
}

bool rtfx_people(void) {
    return rtfx_add_person("Mira Dobreva", "mira@example.test") == RTFX_MIRA &&
           rtfx_add_person("Teo Lazarov", "teo@example.test") == RTFX_TEO &&
           rtfx_add_person("Дара Петкова", "dara@example.test") == RTFX_DARA;
}

void rtfx_expect_begin(const char *first) {
    core_buf_init(&g_fx.expect, g_fx.expect_bytes, sizeof g_fx.expect_bytes);
    core_buf_put_str(&g_fx.expect, core_str_from_cstr(first));
}

void rtfx_expect_add(const char *more) {
    core_buf_put_str(&g_fx.expect, core_str_from_cstr(more));
}

const char *rtfx_expected(void) {
    return core_buf_overflow(&g_fx.expect) ? "(expected text overflowed)" : core_buf_cstr(&g_fx.expect);
}
