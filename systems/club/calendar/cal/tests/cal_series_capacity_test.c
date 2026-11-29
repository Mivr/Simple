#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/calendar/cal/cal.h"

void cfx_id(uint8_t *id, unsigned n);
cal_event_core_t cfx_core(unsigned n, int64_t start, int64_t end, uint8_t brand);
uint8_t cfx_reason(const ev_t *e);
void cfx_set_brand(cal_slice_t *s, uint8_t brand);
void cfx_set_event(cal_slice_t *s, const cal_event_core_t *c);
const cal_entry_t *cfx_entry(const cal_slice_t *s, unsigned n);
cal_series_t csx_series(unsigned n, const char *name);
cal_event_series_t csx_event_series(unsigned event, unsigned series);
cal_gap_t csx_event_gap(unsigned after, unsigned before, uint8_t bounds);
cal_gap_t csx_series_gap(unsigned after, unsigned before, uint8_t bounds);
unsigned csx_send(cal_slice_t *s, uint16_t type, const void *payload, size_t n, ev_t *out);
void csx_fold(cal_slice_t *s, uint16_t type, const void *payload, size_t n);

static cal_slice_t g_s;
static ev_t g_out[CAL_GAP_REMOVES_MAX];

static void fill_series(unsigned count) {
    unsigned i;
    memset(&g_s, 0, sizeof g_s);
    for (i = 1; i <= count; i++) {
        cal_series_t x = csx_series(i, "Filler Series");
        csx_fold(&g_s, CAL_SERIES_SET, &x, sizeof x);
    }
}

static void fill_events(unsigned count) {
    unsigned i;
    memset(&g_s, 0, sizeof g_s);
    cfx_set_brand(&g_s, 1);
    for (i = 1; i <= count; i++) {
        cal_event_core_t c = cfx_core(i, 0, 10, 1);
        cfx_set_event(&g_s, &c);
    }
}

static unsigned put_series(unsigned n, const char *name) {
    cal_series_t x = csx_series(n, name);
    return csx_send(&g_s, CAL_PUT_SERIES, &x, sizeof x, g_out);
}

static unsigned put_event_series(unsigned event, unsigned series) {
    cal_event_series_t x = csx_event_series(event, series);
    return csx_send(&g_s, CAL_PUT_EVENT_SERIES, &x, sizeof x, g_out);
}

static bool full_for(unsigned emitted, const uint8_t *id) {
    return emitted == 1 && g_out[0].h.type == CAL_REJECTED && cfx_reason(&g_out[0]) == CAL_REJECT_FULL &&
           memcmp(g_out[0].p.b, id, 16) == 0;
}

static void t_the_64th_series_is_accepted(ctest_t *t) {
    fill_series(CAL_SERIES_CAP - 1);
    CHECK_EQ_U64(t, put_series(CAL_SERIES_CAP, "Last Room"), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, CAL_SERIES_SET);
    CHECK_EQ_U64(t, g_s.n_series, CAL_SERIES_CAP);
    CHECK_EQ_U64(t, g_s.n_rejected, 0);
}

static void t_the_65th_series_is_full(ctest_t *t) {
    cal_series_t x = csx_series(CAL_SERIES_CAP + 1, "No Room");
    fill_series(CAL_SERIES_CAP);
    CHECK(t, full_for(put_series(CAL_SERIES_CAP + 1, "No Room"), x.id));
    CHECK_EQ_U64(t, g_s.n_series, CAL_SERIES_CAP);
    CHECK_EQ_U64(t, g_s.n_rejected, 1);
}

static void t_a_known_series_updates_on_a_full_table(ctest_t *t) {
    fill_series(CAL_SERIES_CAP);
    CHECK_EQ_U64(t, put_series(9, "Renamed Series"), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, CAL_SERIES_SET);
    CHECK_EQ_STR(t, g_s.series[8].name, "Renamed Series");
}

static void t_bad_data_on_a_full_table_reports_the_data(ctest_t *t) {
    cal_series_t x = csx_series(CAL_SERIES_CAP + 1, "Bad");
    fill_series(CAL_SERIES_CAP);
    x.name[0] = (char)0xFE;
    CHECK_EQ_U64(t, csx_send(&g_s, CAL_PUT_SERIES, &x, sizeof x, g_out), 1);
    CHECK_EQ_U64(t, cfx_reason(&g_out[0]), CAL_REJECT_BAD_TEXT);
}

static void t_a_series_gap_frees_room(ctest_t *t) {
    cal_gap_t g = csx_series_gap(5, 7, 0);
    fill_series(CAL_SERIES_CAP);
    CHECK_EQ_U64(t, csx_send(&g_s, CAL_DROP_SERIES_GAP, &g, sizeof g, g_out), 1);
    CHECK_EQ_U64(t, g_s.n_series, CAL_SERIES_CAP - 1);
    CHECK_EQ_U64(t, put_series(CAL_SERIES_CAP + 1, "Late Arrival"), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, CAL_SERIES_SET);
    CHECK_EQ_U64(t, g_s.n_series, CAL_SERIES_CAP);
    CHECK_EQ_STR(t, g_s.series[5].name, "Late Arrival");
}

static void t_put_event_series_for_a_new_event_on_a_full_calendar_is_full(ctest_t *t) {
    uint8_t id[16];
    fill_events(CAL_EVENTS_CAP);
    cfx_id(id, 9000);
    CHECK(t, full_for(put_event_series(9000, 7), id));
    CHECK_EQ_U64(t, put_event_series(9000, 0), 0);
    CHECK_EQ_U64(t, put_event_series(4, 7), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, CAL_EVENT_SERIES_SET);
    CHECK_EQ_U64(t, g_s.n_events, CAL_EVENTS_CAP);
    CHECK_EQ_U64(t, g_s.n_rejected, 1);
}

static void t_an_event_gap_frees_room_for_a_new_event(ctest_t *t) {
    cal_gap_t g = csx_event_gap(CAL_EVENTS_CAP - 1, 0, CAL_GAP_TO_HIGHEST);
    fill_events(CAL_EVENTS_CAP);
    CHECK_EQ_U64(t, csx_send(&g_s, CAL_DROP_EVENT_GAP, &g, sizeof g, g_out), 1);
    CHECK_EQ_U64(t, g_s.n_events, CAL_EVENTS_CAP - 1);
    CHECK_EQ_U64(t, put_event_series(9000, 7), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, CAL_EVENT_SERIES_SET);
    CHECK(t, cfx_entry(&g_s, 9000) != NULL);
}

CTEST_SUITE("cal_series_capacity",
    {"the_64th_series_is_accepted", t_the_64th_series_is_accepted},
    {"the_65th_series_is_full", t_the_65th_series_is_full},
    {"a_known_series_updates_on_a_full_table", t_a_known_series_updates_on_a_full_table},
    {"bad_data_on_a_full_table_reports_the_data", t_bad_data_on_a_full_table_reports_the_data},
    {"a_series_gap_frees_room", t_a_series_gap_frees_room},
    {"put_event_series_for_a_new_event_on_a_full_calendar_is_full",
     t_put_event_series_for_a_new_event_on_a_full_calendar_is_full},
    {"an_event_gap_frees_room_for_a_new_event", t_an_event_gap_frees_room_for_a_new_event})
