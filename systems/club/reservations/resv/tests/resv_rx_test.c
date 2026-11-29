#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/elog/elog.h"
#include "lib/rt/rx/rx.h"
#include "lib/rt/rxindex/rxindex.h"
#include "systems/club/reservations/resv/tests/rvfx.h"

enum { SLICES = RESV_SLICE_TEXTS + 1, QUEUE = 64, LOG = 1024, INDEX_WORDS = 8192 };

typedef struct {
    rx_t rx;
    rvfx_store_t st;
    uint8_t dummy[SLICES];
    rx_slice_t slices[SLICES];
    ev_t queue[QUEUE];
    ev_t log[LOG];
    uint64_t index[INDEX_WORDS];
} runtime_t;

static rx_wiring_t g_wiring;
static runtime_t g_live, g_again;
static rx_effects_t g_fx;

static void lay_out(runtime_t *run) {
    uint8_t at;
    for (at = 0; at < SLICES; at++) run->slices[at] = (rx_slice_t){&run->dummy[at], 1};
    run->slices[CLUB_SLICE_CALENDAR] = (rx_slice_t){&run->st.cal, sizeof run->st.cal};
    run->slices[RESV_SLICE_CORE] = (rx_slice_t){&run->st.core, sizeof run->st.core};
    run->slices[RESV_SLICE_TEXTS] = (rx_slice_t){&run->st.texts, sizeof run->st.texts};
}

static bool start(runtime_t *run) {
    rx_config_t config;
    g_wiring = rvfx_wiring();
    if (rxwire_index_bytes(&g_wiring) > sizeof run->index) return false;
    rvfx_reset(&run->st);
    lay_out(run);
    config = (rx_config_t){
        .wiring = &g_wiring,
        .slices = run->slices,
        .n_slices = SLICES,
        .queue = run->queue,
        .qcap = QUEUE,
        .log_storage = run->log,
        .log_cap = LOG,
        .index_storage = run->index,
        .index_cap = sizeof run->index,
        .scratch = NULL,
        .scratch_cap = 0,
        .versions = RX_VERSIONS_BY_CALL,
    };
    return rx_init(&run->rx, &config);
}

static unsigned step(const ev_t *e) {
    if (!rx_push(&g_live.rx, e) || !rx_step(&g_live.rx, &g_fx) || g_fx.flags != 0) return 1000;
    return g_fx.n;
}

static unsigned run(uint16_t type, const void *payload, size_t n) {
    ev_t e = rvfx_ev(type, payload, n);
    return step(&e);
}

static unsigned run_calendar(uint16_t type, const void *payload, size_t n) {
    ev_t e;
    size_t i;
    memset(&e, 0, sizeof e);
    for (i = 0; i < cal_n_types; i++) {
        if (cal_types[i].id == type && ev_put(&e, &cal_types[i], payload, n)) return step(&e);
    }
    return 1000;
}

static unsigned tick(void) {
    club_tick_t now = {RVFX_NOW, 1000};
    ev_t e;
    if (!ev_put(&e, rvfx_tick_row(), &now, sizeof now)) return 1000;
    return step(&e);
}

static unsigned add_event(void) {
    cal_brand_t b;
    cal_event_core_t c;
    memset(&b, 0, sizeof b);
    b.brand = 1;
    memset(&c, 0, sizeof c);
    rvfx_event_id(c.id, 1);
    c.start_utc = RVFX_EVENT_START;
    c.end_utc = RVFX_EVENT_END;
    c.brand = 1;
    c.status = 1;
    return run_calendar(CAL_PUT_BRAND, &b, sizeof b) + run_calendar(CAL_PUT_EVENT, &c, sizeof c);
}

static unsigned put_row(void) {
    resv_core_t c = rvfx_core(1, 1, "booth-1", 4, 1290);
    uint8_t id[16];
    textparts_part_t p;
    unsigned facts;
    c.texts = RESV_T_NAME;
    facts = run(RESV_PUT, &c, sizeof c);
    rvfx_id(id, 1);
    p = rvfx_part(id, RESV_TEXT_NAME, "Mira Example", 0);
    return facts + run(RESV_PUT_TEXT, &p, sizeof p);
}

static unsigned ask_cancel(void) {
    resv_request_t r = rvfx_cancel(1);
    return run(RESV_REQUEST, &r, sizeof r);
}

static unsigned send_reason(uint32_t change) {
    uint8_t owner[16];
    textparts_part_t p;
    club_id_from_u32(owner, change);
    p = rvfx_part(owner, RESV_TEXT_REASON, "Guest called to cancel", 0);
    return run(RESV_REQUEST_TEXT, &p, sizeof p);
}

static unsigned apply(uint32_t change) {
    resv_outcome_t o = rvfx_outcome(change, NULL);
    return run(RESV_APPLY, &o, sizeof o);
}

static void t_the_composed_wiring_starts_the_runtime(ctest_t *t) {
    CHECK(t, start(&g_live));
    CHECK_EQ_U64(t, add_event(), 2);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_live.rx)), 2);
    CHECK(t, cal_event(&g_live.st.cal, g_live.st.cal.ev[0].core.id) != NULL);
}

static void t_a_pulled_row_folds_into_both_slices(ctest_t *t) {
    CHECK(t, start(&g_live));
    (void)add_event();
    CHECK_EQ_U64(t, put_row(), 2);
    CHECK_EQ_U64(t, g_fx.ev[0].h.type, RESV_TEXT_SET);
    CHECK_EQ_U64(t, g_fx.ev[0].h.seq, 4);
    CHECK_EQ_U64(t, g_live.st.core.n_records, 1);
    CHECK(t, rvfx_str_is(rvfx_text(&g_live.st, 1, RESV_TEXT_NAME), "Mira Example"));
    CHECK_EQ_U64(t, rx_version(&g_live.rx, RESV_SLICE_CORE), 1);
    CHECK_EQ_U64(t, rx_version(&g_live.rx, RESV_SLICE_TEXTS), 2);
    CHECK_EQ_U64(t, put_row(), 0);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_live.rx)), 4);
}

static void t_a_change_runs_its_lifecycle_through_the_runtime(ctest_t *t) {
    CHECK(t, start(&g_live));
    (void)add_event();
    (void)put_row();
    CHECK_EQ_U64(t, ask_cancel(), 1);
    CHECK_EQ_U64(t, g_fx.ev[0].h.type, RESV_REQUESTED);
    CHECK_EQ_U64(t, send_reason(1), 1);
    CHECK_EQ_U64(t, tick(), 0);
    CHECK_EQ_U64(t, apply(1), 1);
    CHECK_EQ_U64(t, g_fx.ev[0].h.type, RESV_APPLIED);
    CHECK_EQ_U64(t, rvfx_mirror(&g_live.st, 1)->core.status, RESV_CANCELLED);
    CHECK_EQ_U64(t, rvfx_mark(&g_live.st, 1), RESV_IN_SYNC);
}

static void t_the_tick_fails_an_incomplete_change_once(ctest_t *t) {
    CHECK(t, start(&g_live));
    (void)add_event();
    (void)put_row();
    CHECK_EQ_U64(t, ask_cancel(), 1);
    CHECK_EQ_U64(t, tick(), 1);
    CHECK_EQ_U64(t, g_fx.ev[0].h.type, RESV_FAILED);
    CHECK_EQ_U64(t, tick(), 0);
    CHECK_EQ_U64(t, rvfx_mark(&g_live.st, 1), RESV_MARK_FAILED);
}

static size_t replay_into(runtime_t *run_again) {
    elog_it_t it;
    const ev_t *e;
    size_t n = 0;
    if (!start(run_again) || !elog_since(rx_log(&g_live.rx), elog_oldest(rx_log(&g_live.rx)), &it)) return 0;
    while ((e = elog_next(&it)) != NULL) {
        if (!rx_push(&run_again->rx, e) || !rx_step(&run_again->rx, &g_fx) || g_fx.n != 0) return 0;
        n++;
    }
    return n;
}

static void t_replaying_the_runtime_log_rebuilds_the_same_slices(ctest_t *t) {
    resv_request_t r = rvfx_book(1, "terrace-3", 2, 1320, RESV_T_NAME);
    CHECK(t, start(&g_live));
    (void)add_event();
    (void)put_row();
    (void)ask_cancel();
    (void)send_reason(1);
    (void)apply(1);
    (void)run(RESV_REQUEST, &r, sizeof r);
    (void)tick();
    (void)ask_cancel();
    CHECK_EQ_U64(t, replay_into(&g_again), elog_len(rx_log(&g_live.rx)));
    CHECK_EQ_MEM(t, &g_again.st, sizeof g_again.st, &g_live.st, sizeof g_live.st);
}

CTEST_SUITE("resv_rx",
    {"the_composed_wiring_starts_the_runtime", t_the_composed_wiring_starts_the_runtime},
    {"a_pulled_row_folds_into_both_slices", t_a_pulled_row_folds_into_both_slices},
    {"a_change_runs_its_lifecycle_through_the_runtime", t_a_change_runs_its_lifecycle_through_the_runtime},
    {"the_tick_fails_an_incomplete_change_once", t_the_tick_fails_an_incomplete_change_once},
    {"replaying_the_runtime_log_rebuilds_the_same_slices", t_replaying_the_runtime_log_rebuilds_the_same_slices})
