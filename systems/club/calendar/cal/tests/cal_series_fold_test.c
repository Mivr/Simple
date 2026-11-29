#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/calendar/cal/cal.h"

void cfx_id(uint8_t *id, unsigned n);
cal_event_core_t cfx_core(unsigned n, int64_t start, int64_t end, uint8_t brand);
void cfx_set_event(cal_slice_t *s, const cal_event_core_t *c);
const cal_entry_t *cfx_entry(const cal_slice_t *s, unsigned n);
void csx_series_id(uint8_t *id, unsigned n);
cal_series_t csx_series(unsigned n, const char *name);
cal_event_series_t csx_event_series(unsigned event, unsigned series);
void csx_fold(cal_slice_t *s, uint16_t type, const void *payload, size_t n);

static cal_slice_t g_s, g_once;

static void reset_with_event(unsigned n) {
    cal_event_core_t c = cfx_core(n, 1000, 2000, 1);
    memset(&g_s, 0, sizeof g_s);
    cfx_set_event(&g_s, &c);
}

static void set_event_series(unsigned event, unsigned series) {
    cal_event_series_t x = csx_event_series(event, series);
    csx_fold(&g_s, CAL_EVENT_SERIES_SET, &x, sizeof x);
}

static void set_series(unsigned n, const char *name) {
    cal_series_t x = csx_series(n, name);
    csx_fold(&g_s, CAL_SERIES_SET, &x, sizeof x);
}

static void remove_series(unsigned n) {
    cal_series_id_t r;
    csx_series_id(r.id, n);
    csx_fold(&g_s, CAL_SERIES_REMOVED, &r, sizeof r);
}

static void t_event_series_set_on_a_known_entry_stores_the_series(ctest_t *t) {
    uint8_t want[16];
    reset_with_event(1);
    set_event_series(1, 7);
    csx_series_id(want, 7);
    CHECK_EQ_MEM(t, cfx_entry(&g_s, 1)->series, 16, want, 16);
    CHECK_EQ_U64(t, cfx_entry(&g_s, 1)->core.brand, 1);
    CHECK_EQ_U64(t, g_s.n_events, 1);
}

static void t_event_series_set_on_an_unknown_id_makes_a_draft(ctest_t *t) {
    const cal_entry_t *x;
    reset_with_event(1);
    set_event_series(2, 7);
    x = cfx_entry(&g_s, 2);
    CHECK(t, x != NULL);
    CHECK_EQ_U64(t, g_s.n_events, 2);
    CHECK_EQ_U64(t, x->core.brand, 0);
    CHECK_EQ_I64(t, x->core.start_utc, 0);
    CHECK_EQ_U64(t, x->series[0], 0x5E);
}

static void t_event_series_set_with_zero_clears_the_series(ctest_t *t) {
    static const uint8_t zero[16] = {0};
    reset_with_event(1);
    set_event_series(1, 7);
    set_event_series(1, 0);
    CHECK_EQ_MEM(t, cfx_entry(&g_s, 1)->series, 16, zero, 16);
    CHECK_EQ_U64(t, g_s.n_events, 1);
}

static void t_event_series_set_on_a_full_calendar_is_dropped_and_counted(ctest_t *t) {
    unsigned i;
    memset(&g_s, 0, sizeof g_s);
    for (i = 0; i < CAL_EVENTS_CAP; i++) {
        cal_event_core_t c = cfx_core(i, 0, 1, 1);
        cfx_set_event(&g_s, &c);
    }
    set_event_series(9000, 7);
    CHECK(t, cfx_entry(&g_s, 9000) == NULL);
    CHECK_EQ_U64(t, g_s.n_rejected, 1);
    set_event_series(3, 7);
    CHECK_EQ_U64(t, cfx_entry(&g_s, 3)->series[0], 0x5E);
    CHECK_EQ_U64(t, g_s.n_rejected, 1);
}

static void t_series_set_adds_then_overwrites(ctest_t *t) {
    memset(&g_s, 0, sizeof g_s);
    set_series(4, "Invented Monthly");
    CHECK_EQ_U64(t, g_s.n_series, 1);
    CHECK_EQ_STR(t, g_s.series[0].name, "Invented Monthly");
    set_series(4, "Invented Weekly");
    CHECK_EQ_U64(t, g_s.n_series, 1);
    CHECK_EQ_STR(t, g_s.series[0].name, "Invented Weekly");
    set_series(5, "Other");
    CHECK_EQ_U64(t, g_s.n_series, 2);
    CHECK_EQ_U64(t, g_s.n_rejected, 0);
}

static void t_series_set_with_zero_id_is_dropped_and_counted(ctest_t *t) {
    memset(&g_s, 0, sizeof g_s);
    set_series(0, "Nobody");
    CHECK_EQ_U64(t, g_s.n_series, 0);
    CHECK_EQ_U64(t, g_s.n_rejected, 1);
    CHECK_EQ_U64(t, (uint8_t)g_s.series[0].name[0], 0);
}

static void t_series_set_on_a_full_table_is_dropped_and_counted(ctest_t *t) {
    unsigned i;
    memset(&g_s, 0, sizeof g_s);
    for (i = 1; i <= CAL_SERIES_CAP; i++) set_series(i, "Filler");
    CHECK_EQ_U64(t, g_s.n_series, CAL_SERIES_CAP);
    set_series(CAL_SERIES_CAP + 1, "One Too Many");
    CHECK_EQ_U64(t, g_s.n_series, CAL_SERIES_CAP);
    CHECK_EQ_U64(t, g_s.n_rejected, 1);
    set_series(3, "Renamed");
    CHECK_EQ_STR(t, g_s.series[2].name, "Renamed");
    CHECK_EQ_U64(t, g_s.n_rejected, 1);
}

static void t_series_removed_clears_the_record_and_events_keep_the_id(ctest_t *t) {
    static const uint8_t zero[sizeof(cal_series_t)] = {0};
    reset_with_event(1);
    set_series(7, "Invented Monthly");
    set_event_series(1, 7);
    remove_series(7);
    CHECK_EQ_U64(t, g_s.n_series, 0);
    CHECK_EQ_MEM(t, &g_s.series[0], sizeof g_s.series[0], zero, sizeof zero);
    CHECK_EQ_U64(t, cfx_entry(&g_s, 1)->series[15], 7);
}

static void t_series_removed_for_an_unknown_id_changes_nothing(ctest_t *t) {
    reset_with_event(1);
    set_series(7, "Invented Monthly");
    memcpy(&g_once, &g_s, sizeof g_s);
    remove_series(8);
    remove_series(0);
    CHECK_EQ_MEM(t, &g_s, sizeof g_s, &g_once, sizeof g_once);
}

static void t_event_removed_clears_the_series_of_the_entry(ctest_t *t) {
    cal_event_id_t r;
    cal_event_core_t c = cfx_core(1, 1000, 2000, 1);
    reset_with_event(1);
    set_event_series(1, 7);
    cfx_id(r.id, 1);
    csx_fold(&g_s, CAL_EVENT_REMOVED, &r, sizeof r);
    cfx_set_event(&g_s, &c);
    CHECK_EQ_U64(t, cfx_entry(&g_s, 1)->series[0], 0);
    CHECK_EQ_U64(t, cfx_entry(&g_s, 1)->series[15], 0);
}

static void t_new_set_facts_applied_twice_equal_once(ctest_t *t) {
    reset_with_event(1);
    set_series(7, "Invented Monthly");
    set_event_series(1, 7);
    set_event_series(2, 7);
    memcpy(&g_once, &g_s, sizeof g_s);
    set_series(7, "Invented Monthly");
    set_event_series(1, 7);
    set_event_series(2, 7);
    remove_series(9);
    CHECK_EQ_MEM(t, &g_s, sizeof g_s, &g_once, sizeof g_once);
}

static void t_wrong_version_series_fact_is_ignored(ctest_t *t) {
    cal_series_t x = csx_series(7, "Invented Monthly");
    ev_t e;
    memset(&g_s, 0, sizeof g_s);
    memset(&e, 0, sizeof e);
    e.h.type = CAL_SERIES_SET;
    e.h.ver = 2;
    memcpy(e.p.b, &x, sizeof x);
    cal_fold(&g_s, &e);
    CHECK_EQ_U64(t, g_s.n_series, 0);
    CHECK_EQ_U64(t, g_s.n_rejected, 0);
}

CTEST_SUITE("cal_series_fold",
    {"event_series_set_on_a_known_entry_stores_the_series", t_event_series_set_on_a_known_entry_stores_the_series},
    {"event_series_set_on_an_unknown_id_makes_a_draft", t_event_series_set_on_an_unknown_id_makes_a_draft},
    {"event_series_set_with_zero_clears_the_series", t_event_series_set_with_zero_clears_the_series},
    {"event_series_set_on_a_full_calendar_is_dropped_and_counted",
     t_event_series_set_on_a_full_calendar_is_dropped_and_counted},
    {"series_set_adds_then_overwrites", t_series_set_adds_then_overwrites},
    {"series_set_with_zero_id_is_dropped_and_counted", t_series_set_with_zero_id_is_dropped_and_counted},
    {"series_set_on_a_full_table_is_dropped_and_counted", t_series_set_on_a_full_table_is_dropped_and_counted},
    {"series_removed_clears_the_record_and_events_keep_the_id",
     t_series_removed_clears_the_record_and_events_keep_the_id},
    {"series_removed_for_an_unknown_id_changes_nothing", t_series_removed_for_an_unknown_id_changes_nothing},
    {"event_removed_clears_the_series_of_the_entry", t_event_removed_clears_the_series_of_the_entry},
    {"new_set_facts_applied_twice_equal_once", t_new_set_facts_applied_twice_equal_once},
    {"wrong_version_series_fact_is_ignored", t_wrong_version_series_fact_is_ignored})
