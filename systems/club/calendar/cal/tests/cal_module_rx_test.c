#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/elog/elog.h"
#include "lib/rt/rx/rx.h"
#include "lib/rt/rxindex/rxindex.h"
#include "systems/club/calendar/cal/cal.h"

cal_event_core_t cfx_core(unsigned n, int64_t start, int64_t end, uint8_t brand);
cal_brand_t cfx_brand(uint8_t brand, const char *name, const char *url);
ev_t cfx_ev(uint16_t type, const void *payload, size_t n);
const cal_entry_t *cfx_entry(const cal_slice_t *s, unsigned n);
cal_series_t csx_series(unsigned n, const char *name);
cal_event_series_t csx_event_series(unsigned event, unsigned series);
cal_gap_t csx_event_gap(unsigned after, unsigned before, uint8_t bounds);
unsigned csx_removed_number(const ev_t *e);

enum { QUEUE_CAP = 64, LOG_CAP = 256, INDEX_WORDS = 4096, EVENTS = 10 };

typedef struct {
    rx_t rx;
    cal_slice_t cal;
    rx_slice_t slice;
    ev_t queue[QUEUE_CAP];
    ev_t log[LOG_CAP];
    uint64_t index[INDEX_WORDS];
} runtime_t;

static rx_fold_desc_t g_folds[1];
static rx_reactor_desc_t g_reactors[1];
static rx_wiring_t g_w;
static runtime_t g_live, g_again;
static rx_effects_t g_fx;

static rx_wiring_t wiring_of_module(const club_module_t *m) {
    const club_fold_t *f = &m->folds[0];
    const club_reactor_t *r = &m->reactors[0];
    g_folds[0] = (rx_fold_desc_t){f->slice, f->in, f->n_in, f->fn, f->name};
    g_reactors[0] = (rx_reactor_desc_t){r->in,       r->n_in,     r->reads, r->n_reads, r->emits,
                                        r->n_emits,  r->max_emit, r->rank,  r->fn,      r->name};
    return (rx_wiring_t){m->types, m->n_types, g_folds, m->n_folds, g_reactors, m->n_reactors, CLUB_SLICE_CALENDAR + 1};
}

static bool start(runtime_t *r) {
    rx_config_t cfg;
    g_w = wiring_of_module(&cal_module);
    memset(&r->cal, 0, sizeof r->cal);
    r->slice = (rx_slice_t){&r->cal, sizeof r->cal};
    if (rxwire_index_bytes(&g_w) > sizeof r->index) return false;
    cfg = (rx_config_t){&g_w, &r->slice, 1, r->queue, QUEUE_CAP, r->log, LOG_CAP, r->index, sizeof r->index, NULL, 0,
                        RX_VERSIONS_BY_CALL};
    return rx_init(&r->rx, &cfg);
}

static unsigned run(uint16_t type, const void *payload, size_t n) {
    ev_t e = cfx_ev(type, payload, n);
    if (!rx_push(&g_live.rx, &e) || !rx_step(&g_live.rx, &g_fx) || g_fx.flags != 0) return 1000;
    return g_fx.n;
}

static unsigned fill_calendar(void) {
    cal_brand_t b = cfx_brand(1, "Invented House", "https://events.example/a/");
    cal_series_t s = csx_series(3, "Invented Monthly");
    unsigned k = run(CAL_PUT_BRAND, &b, sizeof b) + run(CAL_PUT_SERIES, &s, sizeof s), i;
    for (i = 1; i <= EVENTS; i++) {
        cal_event_core_t c = cfx_core(i, 1000 * (int64_t)i, 1000 * (int64_t)i + 500, 1);
        cal_event_series_t es = csx_event_series(i, 3);
        k += run(CAL_PUT_EVENT, &c, sizeof c) + run(CAL_PUT_EVENT_SERIES, &es, sizeof es);
    }
    return k;
}

static void t_module_exports_19_types_one_fold_and_one_reactor(ctest_t *t) {
    CHECK_EQ_STR(t, cal_module.name, "cal");
    CHECK(t, cal_module.types == cal_types);
    CHECK_EQ_U64(t, cal_module.n_types, 19);
    CHECK_EQ_U64(t, cal_module.n_folds, 1);
    CHECK_EQ_U64(t, cal_module.folds[0].slice, CLUB_SLICE_CALENDAR);
    CHECK_EQ_U64(t, cal_module.folds[0].bytes, sizeof(cal_slice_t));
    CHECK_EQ_U64(t, cal_module.folds[0].n_in, 9);
    CHECK_EQ_STR(t, cal_module.folds[0].name, "cal");
    CHECK_EQ_U64(t, cal_module.n_reactors, 1);
    CHECK_EQ_U64(t, cal_module.reactors[0].n_in, 10);
    CHECK_EQ_U64(t, cal_module.reactors[0].n_emits, 9);
    CHECK_EQ_U64(t, cal_module.reactors[0].max_emit, 8);
    CHECK_EQ_U64(t, cal_module.reactors[0].rank, CLUB_RANK_DOMAIN);
    CHECK_EQ_U64(t, cal_module.reactors[0].n_reads, 1);
    CHECK_EQ_U64(t, cal_module.reactors[0].reads[0], CLUB_SLICE_CALENDAR);
    CHECK_EQ_STR(t, cal_module.reactors[0].name, "cal_import");
}

static void t_wiring_of_the_module_validates_with_depth_2_and_fanout_8(ctest_t *t) {
    rx_wiring_t w = wiring_of_module(&cal_module);
    rxwire_report_t rep;
    CHECK_EQ_I64(t, rxwire_validate(&w, &rep), RXW_OK);
    CHECK_EQ_U64(t, rep.depth, 2);
    CHECK_EQ_U64(t, rep.fanout, 8);
}

static void t_a_gap_removes_8_events_through_rx(ctest_t *t) {
    cal_gap_t g = csx_event_gap(1, 0, CAL_GAP_TO_HIGHEST);
    uint64_t logged;
    unsigned i;
    CHECK(t, start(&g_live));
    CHECK_EQ_U64(t, fill_calendar(), 2 + 2 * EVENTS);
    logged = elog_len(rx_log(&g_live.rx));
    CHECK_EQ_U64(t, run(CAL_DROP_EVENT_GAP, &g, sizeof g), 8);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_live.rx)), logged + 8);
    for (i = 0; i < 8; i++) {
        CHECK_EQ_U64(t, g_fx.ev[i].h.type, CAL_EVENT_REMOVED);
        CHECK_EQ_U64(t, csx_removed_number(&g_fx.ev[i]), 2 + i);
        CHECK_EQ_U64(t, g_fx.ev[i].h.seq, logged + 1 + i);
    }
    CHECK_EQ_U64(t, g_live.cal.n_events, 2);
    CHECK(t, cfx_entry(&g_live.cal, 1) != NULL && cfx_entry(&g_live.cal, 10) != NULL);
    CHECK_EQ_U64(t, run(CAL_DROP_EVENT_GAP, &g, sizeof g), 1);
}

static unsigned replay_into(runtime_t *r) {
    elog_it_t it;
    const ev_t *e;
    unsigned n = 0;
    if (!start(r) || !elog_since(rx_log(&g_live.rx), elog_oldest(rx_log(&g_live.rx)), &it)) return 0;
    while ((e = elog_next(&it)) != NULL) {
        if (!rx_push(&r->rx, e) || !rx_step(&r->rx, &g_fx) || g_fx.n != 0) return 0;
        n++;
    }
    return n;
}

static void t_replaying_the_log_rebuilds_series_and_removals(ctest_t *t) {
    cal_gap_t g = csx_event_gap(3, 6, 0);
    CHECK(t, start(&g_live));
    CHECK(t, fill_calendar() > 0);
    CHECK_EQ_U64(t, run(CAL_DROP_EVENT_GAP, &g, sizeof g), 2);
    CHECK_EQ_U64(t, replay_into(&g_again), elog_len(rx_log(&g_live.rx)));
    CHECK_EQ_MEM(t, &g_again.cal, sizeof g_again.cal, &g_live.cal, sizeof g_live.cal);
    CHECK_EQ_U64(t, g_again.cal.n_series, 1);
    CHECK_EQ_U64(t, g_again.cal.n_events, EVENTS - 2);
}

CTEST_SUITE("cal_module_rx",
    {"module_exports_19_types_one_fold_and_one_reactor", t_module_exports_19_types_one_fold_and_one_reactor},
    {"wiring_of_the_module_validates_with_depth_2_and_fanout_8",
     t_wiring_of_the_module_validates_with_depth_2_and_fanout_8},
    {"a_gap_removes_8_events_through_rx", t_a_gap_removes_8_events_through_rx},
    {"replaying_the_log_rebuilds_series_and_removals", t_replaying_the_log_rebuilds_series_and_removals})
