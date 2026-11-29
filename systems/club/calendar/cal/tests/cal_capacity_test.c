#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/calendar/cal/cal.h"

void cfx_id(uint8_t *id, unsigned n);
cal_event_core_t cfx_core(unsigned n, int64_t start, int64_t end, uint8_t brand);
cal_event_text_t cfx_text(unsigned n, const char *text);
ev_t cfx_ev(uint16_t type, const void *payload, size_t n);
unsigned cfx_react(const cal_slice_t *s, const ev_t *cmd, ev_t *out, uint8_t cap);
unsigned cfx_import(cal_slice_t *s, const ev_t *cmd, ev_t *out);
uint8_t cfx_reason(const ev_t *e);
void cfx_set_brand(cal_slice_t *s, uint8_t brand);
void cfx_set_event(cal_slice_t *s, const cal_event_core_t *c);
const cal_entry_t *cfx_entry(const cal_slice_t *s, unsigned n);

static cal_slice_t g_s;
static ev_t g_out[8];

static void fill_with_events(unsigned count) {
    unsigned i;
    memset(&g_s, 0, sizeof g_s);
    cfx_set_brand(&g_s, 1);
    for (i = 0; i < count; i++) {
        cal_event_core_t c = cfx_core(i, (int64_t)i, (int64_t)i + 10, 1);
        cfx_set_event(&g_s, &c);
    }
}

static unsigned put_core(unsigned n, int64_t end) {
    cal_event_core_t c = cfx_core(n, 0, end, 1);
    ev_t e = cfx_ev(CAL_PUT_EVENT, &c, sizeof c);
    return cfx_import(&g_s, &e, g_out);
}

static unsigned put_text(uint16_t type, unsigned n, const char *text) {
    cal_event_text_t x = cfx_text(n, text);
    ev_t e = cfx_ev(type, &x, sizeof x);
    return cfx_import(&g_s, &e, g_out);
}

static unsigned drop(unsigned n) {
    cal_event_id_t d;
    ev_t e;
    cfx_id(d.id, n);
    e = cfx_ev(CAL_DROP_EVENT, &d, sizeof d);
    return cfx_import(&g_s, &e, g_out);
}

static bool rejected_full(unsigned emitted, unsigned n) {
    uint8_t id[16];
    cfx_id(id, n);
    return emitted == 1 && g_out[0].h.type == CAL_REJECTED && cfx_reason(&g_out[0]) == CAL_REJECT_FULL &&
           memcmp(g_out[0].p.b, id, 16) == 0;
}

static void t_last_free_slot_is_accepted(ctest_t *t) {
    fill_with_events(CAL_EVENTS_CAP - 1);
    CHECK_EQ_U64(t, put_core(9000, 10), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, CAL_EVENT_SET);
    CHECK_EQ_U64(t, g_s.n_events, CAL_EVENTS_CAP);
    CHECK_EQ_U64(t, g_s.n_rejected, 0);
}

static void t_new_id_on_full_calendar_is_rejected_full(ctest_t *t) {
    fill_with_events(CAL_EVENTS_CAP);
    CHECK(t, rejected_full(put_core(9000, 10), 9000));
    CHECK(t, rejected_full(put_text(CAL_PUT_NAME, 9001, "x"), 9001));
    CHECK(t, rejected_full(put_text(CAL_PUT_SLUG, 9002, "x"), 9002));
    CHECK_EQ_U64(t, g_s.n_events, CAL_EVENTS_CAP);
    CHECK_EQ_U64(t, g_s.n_rejected, 3);
    CHECK(t, cfx_entry(&g_s, 9000) == NULL);
}

static void t_known_id_on_full_calendar_still_updates(ctest_t *t) {
    fill_with_events(CAL_EVENTS_CAP);
    CHECK_EQ_U64(t, put_core(5, 99), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, CAL_EVENT_SET);
    CHECK_EQ_U64(t, put_text(CAL_PUT_NAME, 5, "Five"), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, CAL_EVENT_NAMED);
    CHECK_EQ_I64(t, cfx_entry(&g_s, 5)->core.end_utc, 99);
}

static void t_invalid_data_on_full_calendar_reports_the_data(ctest_t *t) {
    cal_event_core_t c = cfx_core(9000, 10, 5, 1);
    ev_t e = cfx_ev(CAL_PUT_EVENT, &c, sizeof c);
    fill_with_events(CAL_EVENTS_CAP);
    CHECK_EQ_U64(t, cfx_import(&g_s, &e, g_out), 1);
    CHECK_EQ_U64(t, cfx_reason(&g_out[0]), CAL_REJECT_BAD_TIME);
}

static void t_drop_frees_a_slot_for_a_new_id(ctest_t *t) {
    fill_with_events(CAL_EVENTS_CAP);
    CHECK_EQ_U64(t, drop(7), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, CAL_EVENT_REMOVED);
    CHECK_EQ_U64(t, g_s.n_events, CAL_EVENTS_CAP - 1);
    CHECK_EQ_U64(t, put_core(9000, 10), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, CAL_EVENT_SET);
    CHECK(t, cfx_entry(&g_s, 9000) != NULL);
}

static void t_drop_of_unknown_id_emits_nothing(ctest_t *t) {
    fill_with_events(3);
    CHECK_EQ_U64(t, drop(42), 0);
    CHECK_EQ_U64(t, drop(1), 1);
    CHECK_EQ_U64(t, drop(1), 0);
    CHECK_EQ_U64(t, g_s.n_events, 2);
}

static void t_name_before_core_creates_a_draft_entry(ctest_t *t) {
    fill_with_events(0);
    CHECK_EQ_U64(t, put_text(CAL_PUT_NAME, 8, "Early Name"), 1);
    CHECK_EQ_U64(t, g_s.n_events, 1);
    CHECK_EQ_U64(t, cfx_entry(&g_s, 8)->core.status, 0);
    CHECK_EQ_U64(t, put_core(8, 10), 1);
    CHECK_EQ_STR(t, cfx_entry(&g_s, 8)->name, "Early Name");
    CHECK_EQ_U64(t, g_s.n_events, 1);
}

static void t_facts_unknown_types_and_null_args_emit_nothing(ctest_t *t) {
    cal_event_core_t c = cfx_core(1, 0, 10, 1);
    ev_t fact = cfx_ev(CAL_EVENT_SET, &c, sizeof c), old = cfx_ev(CAL_PUT_EVENT, &c, sizeof c);
    rx_emit_t out = {g_out, 0, 1};
    const void *none[1] = {NULL};
    fill_with_events(0);
    old.h.ver = 2;
    CHECK_EQ_U64(t, cfx_react(&g_s, &fact, g_out, 1), 0);
    CHECK_EQ_U64(t, cfx_react(&g_s, &old, g_out, 1), 0);
    cal_import_react(none, &fact, &out);
    cal_import_react(NULL, &fact, &out);
    CHECK_EQ_U64(t, out.n, 0);
}

static void t_zero_emit_capacity_sets_the_overflow_mark(ctest_t *t) {
    fill_with_events(0);
    {
        cal_event_core_t c = cfx_core(1, 0, 10, 1);
        ev_t e = cfx_ev(CAL_PUT_EVENT, &c, sizeof c);
        CHECK_EQ_U64(t, cfx_react(&g_s, &e, g_out, 0), 1);
    }
    CHECK_EQ_U64(t, g_s.n_events, 0);
}

CTEST_SUITE("cal_capacity",
    {"last_free_slot_is_accepted", t_last_free_slot_is_accepted},
    {"new_id_on_full_calendar_is_rejected_full", t_new_id_on_full_calendar_is_rejected_full},
    {"known_id_on_full_calendar_still_updates", t_known_id_on_full_calendar_still_updates},
    {"invalid_data_on_full_calendar_reports_the_data", t_invalid_data_on_full_calendar_reports_the_data},
    {"drop_frees_a_slot_for_a_new_id", t_drop_frees_a_slot_for_a_new_id},
    {"drop_of_unknown_id_emits_nothing", t_drop_of_unknown_id_emits_nothing},
    {"name_before_core_creates_a_draft_entry", t_name_before_core_creates_a_draft_entry},
    {"facts_unknown_types_and_null_args_emit_nothing", t_facts_unknown_types_and_null_args_emit_nothing},
    {"zero_emit_capacity_sets_the_overflow_mark", t_zero_emit_capacity_sets_the_overflow_mark})
