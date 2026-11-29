#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/elog/elog.h"
#include "lib/rt/rx/rx.h"
#include "lib/rt/rxindex/rxindex.h"
#include "systems/club/calendar/cal/cal.h"

rx_wiring_t cfx_wiring(void);
void cfx_id(uint8_t *id, unsigned n);
cal_event_core_t cfx_core(unsigned n, int64_t start, int64_t end, uint8_t brand);
cal_event_text_t cfx_text(unsigned n, const char *text);
cal_brand_t cfx_brand(uint8_t brand, const char *name, const char *url);
ev_t cfx_ev(uint16_t type, const void *payload, size_t n);
uint8_t cfx_reason(const ev_t *e);
const cal_entry_t *cfx_entry(const cal_slice_t *s, unsigned n);

static rx_wiring_t g_w;
static cal_slice_t g_cal, g_replayed, g_scratch;
static rx_slice_t g_slices[2];
static ev_t g_queue[64], g_queue2[64], g_log[1024], g_log2[1024];
static uint64_t g_index[4096], g_index2[4096];
static rx_t g_rx, g_rx2;
static rx_effects_t g_fx;

static bool start_runtime(rx_t *rx, cal_slice_t *cal, rx_slice_t *slice, ev_t *queue, ev_t *log, uint64_t *index) {
    rx_config_t cfg;
    g_w = cfx_wiring();
    memset(cal, 0, sizeof *cal);
    *slice = (rx_slice_t){cal, sizeof *cal};
    if (rxwire_index_bytes(&g_w) > sizeof g_index) return false;
    cfg = (rx_config_t){&g_w, slice, 1, queue, 64, log, 1024, index, sizeof g_index, &g_scratch, sizeof g_scratch,
                        RX_VERSIONS_BY_CONTENT};
    return rx_init(rx, &cfg);
}

static bool start(void) {
    return start_runtime(&g_rx, &g_cal, &g_slices[0], g_queue, g_log, g_index);
}

static bool push(uint16_t type, const void *payload, size_t n) {
    ev_t e = cfx_ev(type, payload, n);
    return rx_push(&g_rx, &e);
}

static unsigned push_import(unsigned n, const char *name, int64_t end) {
    cal_brand_t b = cfx_brand(1, "Invented Brand", "https://events.example/e/");
    cal_event_core_t c = cfx_core(n, 1000, end, 1);
    cal_event_text_t nm = cfx_text(n, name), sl = cfx_text(n, "invented-slug");
    unsigned ok = push(CAL_PUT_BRAND, &b, sizeof b);
    ok += push(CAL_PUT_EVENT, &c, sizeof c);
    ok += push(CAL_PUT_NAME, &nm, sizeof nm);
    ok += push(CAL_PUT_SLUG, &sl, sizeof sl);
    return ok;
}

static unsigned step_all(uint16_t *types, uint64_t *seqs, unsigned cap) {
    unsigned n = 0;
    while (rx_step(&g_rx, &g_fx)) {
        if (g_fx.flags != 0) return 1000;
        if (g_fx.n == 1 && n < cap) {
            types[n] = g_fx.ev[0].h.type;
            seqs[n] = g_fx.ev[0].h.seq;
        }
        n += g_fx.n;
    }
    return n;
}

static void t_import_through_rx_emits_and_logs_only_facts(ctest_t *t) {
    uint16_t types[8] = {0};
    uint64_t seqs[8] = {0};
    CHECK(t, start());
    CHECK_EQ_U64(t, push_import(1, "Invented Night", 2000), 4);
    CHECK_EQ_U64(t, step_all(types, seqs, 8), 4);
    CHECK_EQ_U64(t, types[0], CAL_BRAND_SET);
    CHECK_EQ_U64(t, types[1], CAL_EVENT_SET);
    CHECK_EQ_U64(t, types[2], CAL_EVENT_NAMED);
    CHECK_EQ_U64(t, types[3], CAL_EVENT_SLUGGED);
    CHECK_EQ_U64(t, seqs[0], 1);
    CHECK_EQ_U64(t, seqs[3], 4);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_rx)), 4);
    CHECK_EQ_STR(t, cfx_entry(&g_cal, 1)->slug, "invented-slug");
    CHECK_EQ_U64(t, g_cal.n_events, 1);
}

static void t_second_identical_import_appends_nothing(ctest_t *t) {
    uint16_t types[8];
    uint64_t seqs[8];
    CHECK(t, start());
    CHECK_EQ_U64(t, push_import(1, "Invented Night", 2000), 4);
    CHECK_EQ_U64(t, step_all(types, seqs, 8), 4);
    CHECK_EQ_U64(t, push_import(1, "Invented Night", 2000), 4);
    CHECK_EQ_U64(t, step_all(types, seqs, 8), 0);
    CHECK_EQ_U64(t, push_import(1, "Invented Night", 2500), 4);
    CHECK_EQ_U64(t, step_all(types, seqs, 8), 1);
    CHECK_EQ_U64(t, types[0], CAL_EVENT_SET);
    CHECK_EQ_U64(t, seqs[0], 5);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_rx)), 5);
}

static void t_rejection_is_a_logged_effect_and_counted(ctest_t *t) {
    cal_event_core_t bad = cfx_core(2, 3000, 100, 1);
    uint16_t types[8];
    uint64_t seqs[8];
    CHECK(t, start());
    CHECK_EQ_U64(t, push_import(1, "Invented Night", 2000), 4);
    CHECK(t, push(CAL_PUT_EVENT, &bad, sizeof bad));
    CHECK_EQ_U64(t, step_all(types, seqs, 8), 5);
    CHECK_EQ_U64(t, types[4], CAL_REJECTED);
    CHECK_EQ_U64(t, cfx_reason(&g_fx.ev[0]), CAL_REJECT_BAD_TIME);
    CHECK_EQ_U64(t, g_cal.n_rejected, 1);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_rx)), 5);
}

static void run_a_mixed_history(void) {
    cal_event_id_t d;
    cal_event_core_t bad = cfx_core(3, 3000, 100, 1);
    uint16_t types[16];
    uint64_t seqs[16];
    (void)push_import(1, "First", 2000);
    (void)push_import(2, "Second", 2000);
    (void)push_import(1, "First renamed", 2100);
    cfx_id(d.id, 2);
    (void)push(CAL_DROP_EVENT, &d, sizeof d);
    (void)push(CAL_PUT_EVENT, &bad, sizeof bad);
    (void)step_all(types, seqs, 16);
}

static unsigned replay_into_fresh_runtime(void) {
    elog_it_t it;
    const ev_t *e;
    unsigned n = 0;
    rx_effects_t *fx = &g_fx;
    if (!start_runtime(&g_rx2, &g_replayed, &g_slices[1], g_queue2, g_log2, g_index2)) return 0;
    if (!elog_since(rx_log(&g_rx), elog_oldest(rx_log(&g_rx)), &it)) return 0;
    while ((e = elog_next(&it)) != NULL) {
        if (!rx_push(&g_rx2, e) || !rx_step(&g_rx2, fx) || fx->n != 0) return 0;
        n++;
    }
    return n;
}

static void t_replaying_the_log_rebuilds_the_same_slice(ctest_t *t) {
    CHECK(t, start());
    run_a_mixed_history();
    CHECK_EQ_U64(t, g_cal.n_events, 1);
    CHECK_EQ_U64(t, g_cal.n_rejected, 1);
    CHECK_EQ_U64(t, replay_into_fresh_runtime(), elog_len(rx_log(&g_rx)));
    CHECK_EQ_MEM(t, &g_replayed, sizeof g_replayed, &g_cal, sizeof g_cal);
    CHECK_EQ_U64(t, elog_oldest(rx_log(&g_rx2)), 1);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_rx2)), elog_len(rx_log(&g_rx)));
}

CTEST_SUITE("cal_rx",
    {"import_through_rx_emits_and_logs_only_facts", t_import_through_rx_emits_and_logs_only_facts},
    {"second_identical_import_appends_nothing", t_second_identical_import_appends_nothing},
    {"rejection_is_a_logged_effect_and_counted", t_rejection_is_a_logged_effect_and_counted},
    {"replaying_the_log_rebuilds_the_same_slice", t_replaying_the_log_rebuilds_the_same_slice})
