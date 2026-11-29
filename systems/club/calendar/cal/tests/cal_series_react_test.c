#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/calendar/cal/cal.h"

void cfx_id(uint8_t *id, unsigned n);
cal_event_core_t cfx_core(unsigned n, int64_t start, int64_t end, uint8_t brand);
ev_t cfx_ev(uint16_t type, const void *payload, size_t n);
uint8_t cfx_reason(const ev_t *e);
void cfx_set_event(cal_slice_t *s, const cal_event_core_t *c);
const cal_entry_t *cfx_entry(const cal_slice_t *s, unsigned n);
void csx_series_id(uint8_t *id, unsigned n);
cal_series_t csx_series(unsigned n, const char *name);
cal_event_series_t csx_event_series(unsigned event, unsigned series);
unsigned csx_run(cal_slice_t *s, const ev_t *cmd, ev_t *out);
unsigned csx_send(cal_slice_t *s, uint16_t type, const void *payload, size_t n, ev_t *out);

static cal_slice_t g_s;
static ev_t g_out[CAL_GAP_REMOVES_MAX];

static void reset_with_event(unsigned n) {
    cal_event_core_t c = cfx_core(n, 1000, 2000, 1);
    memset(&g_s, 0, sizeof g_s);
    memset(g_out, 0, sizeof g_out);
    cfx_set_event(&g_s, &c);
}

static unsigned put_event_series(unsigned event, unsigned series) {
    cal_event_series_t x = csx_event_series(event, series);
    return csx_send(&g_s, CAL_PUT_EVENT_SERIES, &x, sizeof x, g_out);
}

static unsigned put_series(const cal_series_t *x) {
    return csx_send(&g_s, CAL_PUT_SERIES, x, sizeof *x, g_out);
}

static unsigned drop_series(unsigned n) {
    cal_series_id_t d;
    csx_series_id(d.id, n);
    return csx_send(&g_s, CAL_DROP_SERIES, &d, sizeof d, g_out);
}

static bool rejected_with(unsigned emitted, uint8_t reason, const uint8_t *id) {
    return emitted == 1 && g_out[0].h.type == CAL_REJECTED && cfx_reason(&g_out[0]) == reason &&
           memcmp(g_out[0].p.b, id, 16) == 0;
}

static void t_put_event_series_emits_the_set_and_copies_corr_and_time(ctest_t *t) {
    cal_event_series_t x = csx_event_series(1, 7);
    ev_t cmd = cfx_ev(CAL_PUT_EVENT_SERIES, &x, sizeof x);
    reset_with_event(1);
    cmd.h.corr = 41;
    cmd.h.mono_ms = 9001;
    CHECK_EQ_U64(t, csx_run(&g_s, &cmd, g_out), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, CAL_EVENT_SERIES_SET);
    CHECK_EQ_U64(t, g_out[0].h.corr, 41);
    CHECK_EQ_U64(t, g_out[0].h.mono_ms, 9001);
    CHECK_EQ_MEM(t, g_out[0].p.b, sizeof x, &x, sizeof x);
    CHECK_EQ_U64(t, cfx_entry(&g_s, 1)->series[15], 7);
}

static void t_put_event_series_unchanged_emits_nothing(ctest_t *t) {
    reset_with_event(1);
    CHECK_EQ_U64(t, put_event_series(1, 0), 0);
    CHECK_EQ_U64(t, put_event_series(1, 7), 1);
    CHECK_EQ_U64(t, put_event_series(1, 7), 0);
    CHECK_EQ_U64(t, put_event_series(1, 0), 1);
    CHECK_EQ_U64(t, put_event_series(1, 0), 0);
}

static void t_put_event_series_for_an_unknown_event_with_zero_emits_nothing(ctest_t *t) {
    reset_with_event(1);
    CHECK_EQ_U64(t, put_event_series(2, 0), 0);
    CHECK_EQ_U64(t, g_s.n_events, 1);
    CHECK_EQ_U64(t, put_event_series(2, 7), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, CAL_EVENT_SERIES_SET);
    CHECK_EQ_U64(t, g_s.n_events, 2);
    CHECK_EQ_U64(t, cfx_entry(&g_s, 2)->core.brand, 0);
}

static void t_put_event_series_needs_no_series_record(ctest_t *t) {
    reset_with_event(1);
    CHECK_EQ_U64(t, g_s.n_series, 0);
    CHECK_EQ_U64(t, put_event_series(1, 99), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, CAL_EVENT_SERIES_SET);
    CHECK_EQ_U64(t, g_s.n_rejected, 0);
}

static void t_put_series_emits_the_set_then_nothing_when_unchanged(ctest_t *t) {
    cal_series_t x = csx_series(7, "Invented Monthly"), y = csx_series(7, "Invented Weekly");
    reset_with_event(1);
    CHECK_EQ_U64(t, put_series(&x), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, CAL_SERIES_SET);
    CHECK_EQ_MEM(t, g_out[0].p.b, sizeof x, &x, sizeof x);
    CHECK_EQ_U64(t, put_series(&x), 0);
    CHECK_EQ_U64(t, put_series(&y), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, CAL_SERIES_SET);
    CHECK_EQ_U64(t, g_s.n_series, 1);
}

static void t_put_series_with_zero_id_is_bad_series_before_bad_text(ctest_t *t) {
    cal_series_t x = csx_series(0, "Nobody");
    reset_with_event(1);
    x.name[0] = (char)0xFF;
    CHECK(t, rejected_with(put_series(&x), CAL_REJECT_BAD_SERIES, x.id));
    CHECK_EQ_U64(t, g_s.n_rejected, 1);
    CHECK_EQ_U64(t, g_s.n_series, 0);
}

static void t_put_series_with_invalid_utf8_is_bad_text(ctest_t *t) {
    static const uint8_t bad[][4] = {{'a', 0xFF, 0, 0}, {0xC0, 0xAF, 0, 0}, {0xED, 0xA0, 0x80, 0}, {0xE2, 0x82, 0, 0}};
    size_t i;
    reset_with_event(1);
    for (i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        cal_series_t x = csx_series(7, "");
        memcpy(x.name, bad[i], sizeof bad[i]);
        CHECK(t, rejected_with(put_series(&x), CAL_REJECT_BAD_TEXT, x.id));
    }
    CHECK_EQ_U64(t, g_s.n_series, 0);
}

static void t_put_series_with_bytes_after_a_nul_is_bad_text(ctest_t *t) {
    cal_series_t x = csx_series(7, "Invented");
    reset_with_event(1);
    x.name[CAL_TEXT - 1] = 'x';
    CHECK(t, rejected_with(put_series(&x), CAL_REJECT_BAD_TEXT, x.id));
    memset(x.name, 'z', sizeof x.name);
    CHECK_EQ_U64(t, put_series(&x), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, CAL_SERIES_SET);
}

static void t_drop_series_removes_a_known_series_only(ctest_t *t) {
    cal_series_t x = csx_series(7, "Invented Monthly");
    reset_with_event(1);
    CHECK_EQ_U64(t, drop_series(7), 0);
    CHECK_EQ_U64(t, put_series(&x), 1);
    CHECK_EQ_U64(t, drop_series(8), 0);
    CHECK_EQ_U64(t, drop_series(0), 0);
    CHECK_EQ_U64(t, drop_series(7), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, CAL_SERIES_REMOVED);
    CHECK_EQ_MEM(t, g_out[0].p.b, 16, x.id, 16);
    CHECK_EQ_U64(t, g_s.n_series, 0);
    CHECK_EQ_U64(t, drop_series(7), 0);
}

static void t_new_commands_of_a_wrong_version_emit_nothing(ctest_t *t) {
    cal_series_t x = csx_series(7, "Invented Monthly");
    ev_t cmd = cfx_ev(CAL_PUT_SERIES, &x, sizeof x);
    reset_with_event(1);
    cmd.h.ver = 2;
    CHECK_EQ_U64(t, csx_run(&g_s, &cmd, g_out), 0);
    cmd = cfx_ev(CAL_SERIES_SET, &x, sizeof x);
    CHECK_EQ_U64(t, csx_run(&g_s, &cmd, g_out), 0);
    CHECK_EQ_U64(t, g_s.n_series, 0);
}

CTEST_SUITE("cal_series_react",
    {"put_event_series_emits_the_set_and_copies_corr_and_time",
     t_put_event_series_emits_the_set_and_copies_corr_and_time},
    {"put_event_series_unchanged_emits_nothing", t_put_event_series_unchanged_emits_nothing},
    {"put_event_series_for_an_unknown_event_with_zero_emits_nothing",
     t_put_event_series_for_an_unknown_event_with_zero_emits_nothing},
    {"put_event_series_needs_no_series_record", t_put_event_series_needs_no_series_record},
    {"put_series_emits_the_set_then_nothing_when_unchanged", t_put_series_emits_the_set_then_nothing_when_unchanged},
    {"put_series_with_zero_id_is_bad_series_before_bad_text", t_put_series_with_zero_id_is_bad_series_before_bad_text},
    {"put_series_with_invalid_utf8_is_bad_text", t_put_series_with_invalid_utf8_is_bad_text},
    {"put_series_with_bytes_after_a_nul_is_bad_text", t_put_series_with_bytes_after_a_nul_is_bad_text},
    {"drop_series_removes_a_known_series_only", t_drop_series_removes_a_known_series_only},
    {"new_commands_of_a_wrong_version_emit_nothing", t_new_commands_of_a_wrong_version_emit_nothing})
