#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/calendar/cal/cal.h"

void cfx_id(uint8_t *id, unsigned n);
cal_event_core_t cfx_core(unsigned n, int64_t start, int64_t end, uint8_t brand);
cal_event_text_t cfx_text(unsigned n, const char *text);
cal_brand_t cfx_brand(uint8_t brand, const char *name, const char *url);
ev_t cfx_ev(uint16_t type, const void *payload, size_t n);
const cal_entry_t *cfx_entry(const cal_slice_t *s, unsigned n);
void csx_series_id(uint8_t *id, unsigned n);
cal_series_t csx_series(unsigned n, const char *name);
cal_event_series_t csx_event_series(unsigned event, unsigned series);
cal_gap_t csx_gap(const uint8_t *after, const uint8_t *before, uint8_t bounds);
unsigned csx_run(cal_slice_t *s, const ev_t *cmd, ev_t *out);

enum { LOG_CAP = 128, EVENTS_OUTSIDE = 3, SERIES_OUTSIDE = 2 };

static const unsigned g_event_numbers[EVENTS_OUTSIDE] = {2, 4, 6};
static const unsigned g_event_series[EVENTS_OUTSIDE] = {20, 0, 99};
static const unsigned g_series_numbers[SERIES_OUTSIDE] = {20, 30};

static cal_slice_t g_live, g_replayed, g_once;
static ev_t g_log[LOG_CAP];
static ev_t g_out[CAL_GAP_REMOVES_MAX];
static size_t g_n_log;

static unsigned issue(uint16_t type, const void *payload, size_t n) {
    ev_t cmd = cfx_ev(type, payload, n);
    unsigned k = csx_run(&g_live, &cmd, g_out), i;
    for (i = 0; i < k && i < CAL_GAP_REMOVES_MAX && g_n_log < LOG_CAP; i++) g_log[g_n_log++] = g_out[i];
    return k;
}

static unsigned issue_gap(uint16_t type, const uint8_t *after, const uint8_t *before) {
    uint8_t bounds = (uint8_t)((after == NULL ? CAL_GAP_FROM_LOWEST : 0) | (before == NULL ? CAL_GAP_TO_HIGHEST : 0));
    cal_gap_t g = csx_gap(after, before, bounds);
    return issue(type, &g, sizeof g);
}

static unsigned mirror_series(void) {
    uint8_t prev[16], id[16];
    unsigned k = 0, i;
    for (i = 0; i < SERIES_OUTSIDE; i++) {
        cal_series_t x = csx_series(g_series_numbers[i], i == 0 ? "Invented Monthly" : "Invented Weekly");
        csx_series_id(id, g_series_numbers[i]);
        k += issue(CAL_PUT_SERIES, &x, sizeof x);
        k += issue_gap(CAL_DROP_SERIES_GAP, i == 0 ? NULL : prev, id);
        memcpy(prev, id, sizeof prev);
    }
    return k + issue_gap(CAL_DROP_SERIES_GAP, prev, NULL);
}

static unsigned issue_text(uint16_t type, unsigned n, const char *text) {
    cal_event_text_t x = cfx_text(n, text);
    return issue(type, &x, sizeof x);
}

static unsigned mirror_one_event(unsigned i, const uint8_t *prev) {
    unsigned n = g_event_numbers[i];
    cal_event_core_t c = cfx_core(n, 1796414400 + 86400 * (int64_t)i, 1796443200 + 86400 * (int64_t)i, 1);
    cal_event_series_t es = csx_event_series(n, g_event_series[i]);
    unsigned k = issue(CAL_PUT_EVENT, &c, sizeof c);
    k += issue_text(CAL_PUT_NAME, n, "Invented Night");
    k += issue_text(CAL_PUT_SLUG, n, "invented-night");
    k += issue(CAL_PUT_EVENT_SERIES, &es, sizeof es);
    return k + issue_gap(CAL_DROP_EVENT_GAP, prev, c.id);
}

static unsigned mirror_pass(void) {
    cal_brand_t b = cfx_brand(1, "Invented House", "https://events.example/a/");
    uint8_t prev[16];
    unsigned k = mirror_series() + issue(CAL_PUT_BRAND, &b, sizeof b), i;
    for (i = 0; i < EVENTS_OUTSIDE; i++) {
        k += mirror_one_event(i, i == 0 ? NULL : prev);
        cfx_id(prev, g_event_numbers[i]);
    }
    return k + issue_gap(CAL_DROP_EVENT_GAP, prev, NULL);
}

static void plant_stale_records(void) {
    unsigned stale[] = {1, 3, 5, 7}, i;
    memset(&g_live, 0, sizeof g_live);
    g_n_log = 0;
    for (i = 0; i < 4; i++) {
        cal_event_text_t x = cfx_text(stale[i], "Gone Outside");
        cal_series_t s = csx_series(stale[i] * 10 + 5, "Gone Series");
        ev_t e = cfx_ev(CAL_EVENT_NAMED, &x, sizeof x), f = cfx_ev(CAL_SERIES_SET, &s, sizeof s);
        cal_fold(&g_live, &e);
        cal_fold(&g_live, &f);
    }
}

static void t_a_mirror_pass_removes_what_disappeared_outside(ctest_t *t) {
    plant_stale_records();
    CHECK_EQ_U64(t, mirror_pass(), g_n_log);
    CHECK_EQ_U64(t, g_live.n_events, EVENTS_OUTSIDE);
    CHECK_EQ_U64(t, g_live.n_series, SERIES_OUTSIDE);
    CHECK(t, cfx_entry(&g_live, 1) == NULL && cfx_entry(&g_live, 7) == NULL);
    CHECK(t, cfx_entry(&g_live, 6) != NULL && cfx_entry(&g_live, 6)->series[15] == 99);
    CHECK_EQ_STR(t, cfx_entry(&g_live, 2)->name, "Invented Night");
    CHECK_EQ_U64(t, g_live.n_rejected, 0);
}

static void t_a_second_identical_pass_appends_no_fact(ctest_t *t) {
    plant_stale_records();
    CHECK(t, mirror_pass() > 0);
    memcpy(&g_once, &g_live, sizeof g_live);
    CHECK_EQ_U64(t, mirror_pass(), 0);
    CHECK_EQ_MEM(t, &g_live, sizeof g_live, &g_once, sizeof g_once);
}

static void t_the_facts_of_a_pass_replay_into_the_same_bytes(ctest_t *t) {
    size_t i;
    memset(&g_live, 0, sizeof g_live);
    g_n_log = 0;
    CHECK(t, mirror_pass() > 0);
    memset(&g_replayed, 0, sizeof g_replayed);
    for (i = 0; i < g_n_log; i++) cal_fold(&g_replayed, &g_log[i]);
    CHECK_EQ_MEM(t, &g_replayed, sizeof g_replayed, &g_live, sizeof g_live);
}

static void t_the_facts_of_a_pass_applied_twice_equal_once(ctest_t *t) {
    size_t i;
    memset(&g_live, 0, sizeof g_live);
    g_n_log = 0;
    CHECK(t, mirror_pass() > 0);
    memset(&g_replayed, 0, sizeof g_replayed);
    for (i = 0; i < g_n_log; i++) cal_fold(&g_replayed, &g_log[i]);
    for (i = 0; i < g_n_log; i++) cal_fold(&g_replayed, &g_log[i]);
    CHECK_EQ_MEM(t, &g_replayed, sizeof g_replayed, &g_live, sizeof g_live);
}

static void t_a_pass_that_lists_nothing_sweeps_with_both_bounds(ctest_t *t) {
    plant_stale_records();
    CHECK_EQ_U64(t, issue_gap(CAL_DROP_EVENT_GAP, NULL, NULL), 4);
    CHECK_EQ_U64(t, issue_gap(CAL_DROP_SERIES_GAP, NULL, NULL), 4);
    CHECK_EQ_U64(t, g_live.n_events, 0);
    CHECK_EQ_U64(t, g_live.n_series, 0);
}

CTEST_SUITE("cal_mirror",
    {"a_mirror_pass_removes_what_disappeared_outside", t_a_mirror_pass_removes_what_disappeared_outside},
    {"a_second_identical_pass_appends_no_fact", t_a_second_identical_pass_appends_no_fact},
    {"the_facts_of_a_pass_replay_into_the_same_bytes", t_the_facts_of_a_pass_replay_into_the_same_bytes},
    {"the_facts_of_a_pass_applied_twice_equal_once", t_the_facts_of_a_pass_applied_twice_equal_once},
    {"a_pass_that_lists_nothing_sweeps_with_both_bounds", t_a_pass_that_lists_nothing_sweeps_with_both_bounds})
