#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/rt/dlog/dlog.h"
#include "systems/club/calendar/cal/cal.h"
#include "systems/club/calendar/caltool/caltool.h"
#include "systems/club/root/app/app.h"
#include "systems/club/root/app/tests/appfx.h"

enum { WAVE1_FACTS = 16, DAY = 86400, HOUR = 3600 };

static const char k_wave1_answer[] =
    "{\"now_utc\":\"2027-01-01T00:00:00Z\",\"count\":2,\"events\":["
    "{\"name\":\"Early Night\",\"start_utc\":\"2027-01-01T01:00:00Z\",\"end_utc\":\"2027-01-01T02:00:00Z\","
    "\"brand\":\"Invented Collective\",\"kind\":\"party\",\"sold_out\":false,"
    "\"url\":\"https://events.example/e/early-night\"},"
    "{\"name\":\"Invented Night\",\"start_utc\":\"2027-01-02T00:00:00Z\",\"end_utc\":\"2027-01-02T01:00:00Z\","
    "\"brand\":\"Invented Collective\",\"kind\":\"party\",\"sold_out\":false,"
    "\"url\":\"https://events.example/e/invented-night\"}]}";

static app_t g_app, g_again;
static app_replay_t g_replayed;
static cal_slice_t g_folded;
static ev_t g_facts[WAVE1_FACTS];
static size_t g_n_facts;
static dlog_t g_log;
static _Alignas(8) unsigned char g_io[DLOG_REC_BYTES * 4];
static char g_text[APP_TEXT_CAP];

static const ev_type_t *cal_row_of(uint16_t id) {
    for (size_t i = 0; i < cal_n_types; i++) {
        if (cal_types[i].id == id) {
            return &cal_types[i];
        }
    }
    return NULL;
}

static void fact(uint16_t type, const void *payload, size_t n) {
    ev_t e;
    memset(&e, 0, sizeof e);
    if (g_n_facts < WAVE1_FACTS && ev_put(&e, cal_row_of(type), payload, n)) {
        e.h.corr = (uint32_t)(g_n_facts + 1u);
        e.h.mono_ms = 1000u * (g_n_facts + 1u);
        g_facts[g_n_facts++] = e;
    }
}

static void set_id(uint8_t id[16], unsigned n) {
    memset(id, 0, 16);
    id[0] = 0xA5;
    id[15] = (uint8_t)n;
}

static void text_fact(uint16_t type, unsigned n, const char *text) {
    cal_event_text_t t;
    memset(&t, 0, sizeof t);
    set_id(t.id, n);
    memcpy(t.text, text, strlen(text));
    fact(type, &t, sizeof t);
}

static void event_fact(unsigned n, int64_t start, const char *name, const char *slug) {
    cal_event_core_t c;
    memset(&c, 0, sizeof c);
    set_id(c.id, n);
    c.start_utc = start;
    c.end_utc = start + HOUR;
    c.brand = 1;
    c.status = 1;
    c.kind = 1;
    fact(CAL_EVENT_SET, &c, sizeof c);
    text_fact(CAL_EVENT_NAMED, n, name);
    text_fact(CAL_EVENT_SLUGGED, n, slug);
}

static void wave1_facts(void) {
    cal_brand_t b;
    cal_rejected_t r;
    cal_event_id_t d;
    g_n_facts = 0;
    memset(&b, 0, sizeof b);
    b.brand = 1;
    memcpy(b.name, "Invented Collective", 19);
    memcpy(b.url_base, "https://events.example/e/", 25);
    fact(CAL_BRAND_SET, &b, sizeof b);
    event_fact(1, fx_now() + DAY, "Invented Night", "invented-night");
    event_fact(2, fx_now() - DAY, "Past Night", "past-night");
    event_fact(3, fx_now() + HOUR, "Early Night", "early-night");
    event_fact(4, fx_now() + 2 * DAY, "Dropped Night", "dropped-night");
    memset(&d, 0, sizeof d);
    set_id(d.id, 4);
    fact(CAL_EVENT_REMOVED, &d, sizeof d);
    memset(&r, 0, sizeof r);
    set_id(r.id, 9);
    r.reason = CAL_REJECT_BAD_TIME;
    fact(CAL_REJECTED, &r, sizeof r);
}

static bool write_wave1_log(void) {
    uint64_t n = 0, torn = 0;
    if (dlog_open(&g_log, fx_fs(), app_log_name(), 1, g_io, sizeof g_io, NULL, NULL, &n, &torn) != DLOG_OK) {
        return false;
    }
    for (size_t i = 0; i < g_n_facts; i++) {
        g_facts[i].h.seq = i + 1u;
        if (dlog_append(&g_log, &g_facts[i]) != DLOG_OK) {
            return false;
        }
    }
    return true;
}

static void fold_like_wave1(void) {
    memset(&g_folded, 0, sizeof g_folded);
    for (size_t i = 0; i < g_n_facts; i++) {
        cal_fold(&g_folded, &g_facts[i]);
    }
}

static core_str_t wave1_answer(const json_value_t *args) {
    caltool_ctx_t ctx = {&g_folded, fx_now()};
    core_buf_t text;
    bool is_error = true;
    if (!core_buf_init(&text, g_text, sizeof g_text) || !caltool_tools[0].call(&ctx, args, &text, &is_error) ||
        is_error) {
        return (core_str_t){NULL, 0};
    }
    return core_buf_str(&text);
}

static bool opened_on_wave1_log(void) {
    if (!fx_start()) {
        return false;
    }
    wave1_facts();
    fold_like_wave1();
    return write_wave1_log() && fx_access_log(&g_app) && app_open(&g_app, fx_fs(), NULL, 0, &g_replayed) == APP_OK;
}

static void same_text(ctest_t *t, core_str_t got, core_str_t want) {
    CHECK(t, got.ptr != NULL && want.ptr != NULL && want.len > 0);
    CHECK_EQ_MEM(t, got.ptr, got.len, want.ptr, want.len);
}

static void t_a_wave1_log_replays_into_the_new_root_unchanged(ctest_t *t) {
    size_t bytes = 0;
    const void *cal;
    CHECK(t, opened_on_wave1_log());
    CHECK_EQ_U64(t, g_replayed.events, g_n_facts);
    CHECK_EQ_U64(t, g_replayed.torn_bytes, 0);
    cal = app_slice(&g_app, CLUB_SLICE_CALENDAR, &bytes);
    CHECK(t, cal != NULL);
    CHECK_EQ_MEM(t, cal, bytes, &g_folded, sizeof g_folded);
    CHECK_EQ_U64(t, fx_file_size(app_log_name()), DLOG_HDR_BYTES + g_n_facts * DLOG_REC_BYTES);
}

static void t_list_upcoming_events_answers_as_wave1_did(ctest_t *t) {
    core_str_t r;
    CHECK(t, opened_on_wave1_log());
    r = fx_list(&g_app);
    CHECK_EQ_U64(t, fx_status(r), 200);
    CHECK(t, !fx_tool_error(r));
    same_text(t, fx_tool_text(r), wave1_answer(NULL));
    same_text(t, fx_tool_text(r), (core_str_t){k_wave1_answer, sizeof k_wave1_answer - 1u});
}

static void t_list_upcoming_events_arguments_answer_as_wave1_did(ctest_t *t) {
    static _Alignas(64) unsigned char mem[4096];
    core_arena_t arena;
    const json_value_t *args = NULL;
    core_str_t want, r;
    CHECK(t, opened_on_wave1_log());
    CHECK(t, core_arena_init(&arena, mem, sizeof mem));
    CHECK_EQ_I64(t, json_parse(&arena, core_str_from_cstr("{\"limit\":1,\"brand\":\"INVENTED collective\"}"), NULL,
                               &args, NULL),
                 JSON_OK);
    want = fx_keep(wave1_answer(args), 0);
    r = fx_list_with(&g_app, "{\"limit\":1,\"brand\":\"INVENTED collective\"}");
    same_text(t, fx_tool_text(r), want);
    CHECK_EQ_I64(t, fx_count(r), 1);
}

static void t_a_wave1_log_with_a_new_caller_replays_again_to_the_same_calendar(ctest_t *t) {
    size_t na = 0, nb = 0;
    const void *a, *b;
    core_str_t first;
    CHECK(t, opened_on_wave1_log());
    first = fx_keep(fx_tool_text(fx_list(&g_app)), 1);
    CHECK(t, fx_access_log(&g_again));
    CHECK_EQ_I64(t, app_open(&g_again, fx_fs(), NULL, 0, &g_replayed), APP_OK);
    CHECK_EQ_U64(t, g_replayed.events, g_n_facts + 2u);
    a = app_slice(&g_app, CLUB_SLICE_CALENDAR, &na);
    b = app_slice(&g_again, CLUB_SLICE_CALENDAR, &nb);
    CHECK_EQ_MEM(t, a, na, b, nb);
    same_text(t, fx_tool_text(fx_list(&g_again)), first);
}

CTEST_SUITE("app_wave1_log",
            {"a_wave1_log_replays_into_the_new_root_unchanged", t_a_wave1_log_replays_into_the_new_root_unchanged},
            {"list_upcoming_events_answers_as_wave1_did", t_list_upcoming_events_answers_as_wave1_did},
            {"list_upcoming_events_arguments_answer_as_wave1_did",
             t_list_upcoming_events_arguments_answer_as_wave1_did},
            {"a_wave1_log_with_a_new_caller_replays_again_to_the_same_calendar",
             t_a_wave1_log_with_a_new_caller_replays_again_to_the_same_calendar})
