#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/calendar/cal/cal.h"

void cfx_id(uint8_t *id, unsigned n);
cal_event_core_t cfx_core(unsigned n, int64_t start, int64_t end, uint8_t brand);
cal_event_text_t cfx_text(unsigned n, const char *text);
cal_brand_t cfx_brand(uint8_t brand, const char *name, const char *url);
ev_t cfx_ev(uint16_t type, const void *payload, size_t n);
unsigned cfx_react(const cal_slice_t *s, const ev_t *cmd, ev_t *out, uint8_t cap);
uint64_t csx_hash(uint64_t h, const void *p, size_t n);

enum { STREAM_LEN = 16, WAVE1_ENTRY_BYTES = 153 };

static const uint64_t HASH_START = 0xCBF29CE484222325ull;
static const uint64_t GOLDEN_FACTS_HASH = 791699251236188298ull;
static const uint64_t GOLDEN_SLICE_HASH = 9440502397979698424ull;

static const uint16_t g_want_types[] = {
    CAL_BRAND_SET,     CAL_BRAND_SET, CAL_EVENT_SET,     CAL_EVENT_NAMED, CAL_EVENT_SLUGGED, CAL_EVENT_SET,
    CAL_EVENT_NAMED,   CAL_REJECTED,  CAL_REJECTED,      CAL_EVENT_REMOVED, CAL_EVENT_SET,   CAL_EVENT_SET,
    CAL_EVENT_SLUGGED, CAL_REJECTED,
};

static cal_slice_t g_live, g_replayed;
static ev_t g_cmds[STREAM_LEN], g_facts[STREAM_LEN];
static size_t g_n_cmds, g_n_facts;

static void add_cmd(uint16_t type, const void *payload, size_t n) {
    ev_t e = cfx_ev(type, payload, n);
    e.h.corr = (uint32_t)(g_n_cmds + 1);
    e.h.mono_ms = 1000u * (g_n_cmds + 1);
    g_cmds[g_n_cmds++] = e;
}

static void add_core(unsigned n, int64_t start, int64_t end, uint8_t brand, uint8_t extra, uint8_t flags) {
    cal_event_core_t c = cfx_core(n, start, end, brand);
    c.extra_brands = extra;
    c.flags = flags;
    add_cmd(CAL_PUT_EVENT, &c, sizeof c);
}

static void add_text(uint16_t type, unsigned n, const char *text) {
    cal_event_text_t x = cfx_text(n, text);
    add_cmd(type, &x, sizeof x);
}

static void add_brand(uint8_t brand, const char *name, const char *url) {
    cal_brand_t b = cfx_brand(brand, name, url);
    add_cmd(CAL_PUT_BRAND, &b, sizeof b);
}

static void add_drop(unsigned n) {
    cal_event_id_t d;
    cfx_id(d.id, n);
    add_cmd(CAL_DROP_EVENT, &d, sizeof d);
}

static void add_bad_name(unsigned n) {
    cal_event_text_t x = cfx_text(n, "");
    x.text[0] = (char)0xFF;
    add_cmd(CAL_PUT_NAME, &x, sizeof x);
}

static void build_stream(void) {
    g_n_cmds = 0;
    add_brand(1, "Invented House", "https://events.example/a/");
    add_brand(2, "Invented Guest", "https://events.example/b/");
    add_core(1, 1796414400, 1796443200, 1, 0, 0);
    add_text(CAL_PUT_NAME, 1, "Invented Opening");
    add_text(CAL_PUT_SLUG, 1, "invented-opening-12-04");
    add_core(2, 1796500800, 1796529600, 2, 0x01, 0);
    add_text(CAL_PUT_NAME, 3, "Invented Draft");
    add_core(5, 2000, 1000, 1, 0, 0);
    add_brand(9, "Nine", "");
    add_drop(2);
    add_core(1, 1796414400, 1796443200 + 3600, 1, 0, 1);
    add_core(4, 1797019200, 1797048000, 1, 0, 0);
    add_text(CAL_PUT_SLUG, 4, "invented-later");
    add_text(CAL_PUT_SLUG, 4, "invented-later");
    add_drop(2);
    add_bad_name(6);
}

static void run_stream(void) {
    size_t i;
    memset(&g_live, 0, sizeof g_live);
    memset(g_facts, 0, sizeof g_facts);
    g_n_facts = 0;
    build_stream();
    for (i = 0; i < g_n_cmds; i++) {
        unsigned n = cfx_react(&g_live, &g_cmds[i], &g_facts[g_n_facts], 1);
        if (n == 1 && g_n_facts < STREAM_LEN) cal_fold(&g_live, &g_facts[g_n_facts++]);
    }
}

static uint64_t hash_of_wave1_bytes(const cal_slice_t *s) {
    uint64_t h = HASH_START;
    size_t i;
    for (i = 0; i < CAL_EVENTS_CAP; i++) h = csx_hash(h, &s->ev[i], WAVE1_ENTRY_BYTES);
    h = csx_hash(h, s->brand, sizeof s->brand);
    h = csx_hash(h, &s->n_events, sizeof s->n_events);
    return csx_hash(h, &s->n_rejected, sizeof s->n_rejected);
}

static void t_wave1_commands_yield_the_golden_facts(ctest_t *t) {
    size_t i;
    run_stream();
    CHECK_EQ_U64(t, g_n_cmds, 16);
    CHECK_EQ_U64(t, g_n_facts, sizeof g_want_types / sizeof g_want_types[0]);
    for (i = 0; i < g_n_facts; i++) CHECK_EQ_U64(t, g_facts[i].h.type, g_want_types[i]);
    CHECK_EQ_U64(t, csx_hash(HASH_START, g_facts, g_n_facts * sizeof g_facts[0]), GOLDEN_FACTS_HASH);
    CHECK_EQ_U64(t, hash_of_wave1_bytes(&g_live), GOLDEN_SLICE_HASH);
}

static void replay_facts(void) {
    size_t i;
    run_stream();
    memset(&g_replayed, 0, sizeof g_replayed);
    for (i = 0; i < g_n_facts; i++) cal_fold(&g_replayed, &g_facts[i]);
}

static void t_replayed_wave1_facts_leave_every_series_byte_zero(ctest_t *t) {
    static const uint8_t zero[16] = {0};
    static const cal_series_t empty[CAL_SERIES_CAP];
    size_t i;
    replay_facts();
    CHECK_EQ_MEM(t, &g_replayed, sizeof g_replayed, &g_live, sizeof g_live);
    for (i = 0; i < CAL_EVENTS_CAP; i++) CHECK_EQ_MEM(t, g_replayed.ev[i].series, 16, zero, 16);
    CHECK_EQ_MEM(t, g_replayed.series, sizeof g_replayed.series, empty, sizeof empty);
    CHECK_EQ_U64(t, g_replayed.n_series, 0);
    CHECK_EQ_U64(t, hash_of_wave1_bytes(&g_replayed), GOLDEN_SLICE_HASH);
}

static bool entry_reads_as(const cal_entry_t *x, const cal_event_core_t *core, const char *name, const char *slug) {
    uint8_t want[WAVE1_ENTRY_BYTES];
    memset(want, 0, sizeof want);
    memcpy(want, core, sizeof *core);
    memcpy(want + offsetof(cal_entry_t, name), name, strlen(name));
    memcpy(want + offsetof(cal_entry_t, slug), slug, strlen(slug));
    want[offsetof(cal_entry_t, used)] = 1;
    return x != NULL && memcmp(x, want, sizeof want) == 0;
}

static bool series_of_reads_empty(const cal_slice_t *s, unsigned n) {
    static const uint8_t zero[16] = {0};
    uint8_t id[16], series[16];
    cfx_id(id, n);
    memset(series, 0xAA, sizeof series);
    return !cal_event_series(s, id, series) && memcmp(series, zero, 16) == 0;
}

static const cal_entry_t *event_of(const cal_slice_t *s, unsigned n) {
    uint8_t id[16];
    cfx_id(id, n);
    return cal_event(s, id);
}

static void t_old_bytes_read_the_same_through_the_selectors(ctest_t *t) {
    cal_event_core_t e1 = cfx_core(1, 1796414400, 1796443200 + 3600, 1), e3;
    cal_event_core_t e4 = cfx_core(4, 1797019200, 1797048000, 1);
    unsigned n;
    replay_facts();
    e1.flags = 1;
    memset(&e3, 0, sizeof e3);
    cfx_id(e3.id, 3);
    CHECK(t, entry_reads_as(event_of(&g_replayed, 1), &e1, "Invented Opening", "invented-opening-12-04"));
    CHECK(t, entry_reads_as(event_of(&g_replayed, 3), &e3, "Invented Draft", ""));
    CHECK(t, entry_reads_as(event_of(&g_replayed, 4), &e4, "", "invented-later"));
    CHECK(t, event_of(&g_replayed, 2) == NULL);
    CHECK(t, event_of(&g_replayed, 5) == NULL);
    for (n = 1; n <= 6; n++) CHECK(t, series_of_reads_empty(&g_replayed, n));
    CHECK_EQ_U64(t, g_replayed.n_events, 3);
    CHECK_EQ_U64(t, g_replayed.n_rejected, 3);
}

static void t_old_brands_and_queries_read_the_same(ctest_t *t) {
    const cal_entry_t *out[4];
    const cal_series_t *list[2];
    cal_brand_t b2 = cfx_brand(2, "Invented Guest", "https://events.example/b/");
    replay_facts();
    CHECK_EQ_MEM(t, &g_replayed.brand[1], sizeof b2, &b2, sizeof b2);
    CHECK_EQ_U64(t, g_replayed.brand[2].brand, 0);
    CHECK_EQ_U64(t, cal_upcoming(&g_replayed, 0, 0, out, 4), 2);
    CHECK(t, out[0] == event_of(&g_replayed, 1) && out[1] == event_of(&g_replayed, 4));
    CHECK_EQ_U64(t, cal_events_on_night(&g_replayed, 20791, out, 4), 1);
    CHECK(t, out[0] == event_of(&g_replayed, 1));
    CHECK_EQ_U64(t, cal_series_list(&g_replayed, list, 2), 0);
}

CTEST_SUITE("cal_wave1_log",
    {"wave1_commands_yield_the_golden_facts", t_wave1_commands_yield_the_golden_facts},
    {"replayed_wave1_facts_leave_every_series_byte_zero", t_replayed_wave1_facts_leave_every_series_byte_zero},
    {"old_bytes_read_the_same_through_the_selectors", t_old_bytes_read_the_same_through_the_selectors},
    {"old_brands_and_queries_read_the_same", t_old_brands_and_queries_read_the_same})
