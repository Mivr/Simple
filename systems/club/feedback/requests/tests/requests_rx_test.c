#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/elog/elog.h"
#include "lib/rt/rx/rx.h"
#include "lib/rt/rxindex/rxindex.h"
#include "systems/club/feedback/requests/tests/reqfx.h"

enum { N_SLICES = REQUESTS_SLICE_HISTORY + 1, MAX_FOLDS = 4, QCAP = 64, LOG_CAP = 1024, INDEX_WORDS = 4096 };

typedef struct {
    rx_t rx;
    rfx_store_t st;
    rx_slice_t slices[N_SLICES];
    ev_t queue[QCAP];
    ev_t log[LOG_CAP];
    uint64_t index[INDEX_WORDS];
} runtime_t;

static rx_fold_desc_t g_folds[MAX_FOLDS];
static rx_reactor_desc_t g_reactor;
static rx_wiring_t g_w;
static uint8_t g_other_slices[REQUESTS_SLICE_LIST][8];
static runtime_t g_live, g_again;
static rx_effects_t g_fx;

static bool wire_the_module(const club_module_t *m) {
    const club_reactor_t *r = m->reactors;
    uint8_t i;
    if (m->n_folds > MAX_FOLDS || m->n_reactors != 1) return false;
    for (i = 0; i < m->n_folds; i++) {
        const club_fold_t *f = &m->folds[i];
        g_folds[i] = (rx_fold_desc_t){f->slice, f->in, f->n_in, f->fn, f->name};
    }
    g_reactor = (rx_reactor_desc_t){r->in,     r->n_in,     r->reads, r->n_reads, r->emits,
                                    r->n_emits, r->max_emit, r->rank,  r->fn,      r->name};
    g_w = (rx_wiring_t){m->types, m->n_types, g_folds, m->n_folds, &g_reactor, 1, N_SLICES};
    return true;
}

static void lay_out_slices(runtime_t *rt) {
    uint8_t i;
    for (i = 0; i < REQUESTS_SLICE_LIST; i++) rt->slices[i] = (rx_slice_t){g_other_slices[i], sizeof g_other_slices[i]};
    rt->slices[REQUESTS_SLICE_LIST] = (rx_slice_t){&rt->st.list, sizeof rt->st.list};
    rt->slices[REQUESTS_SLICE_BODIES] = (rx_slice_t){&rt->st.bodies, sizeof rt->st.bodies};
    rt->slices[REQUESTS_SLICE_COMMENTS] = (rx_slice_t){&rt->st.comments, sizeof rt->st.comments};
    rt->slices[REQUESTS_SLICE_HISTORY] = (rx_slice_t){&rt->st.history, sizeof rt->st.history};
}

static bool start(runtime_t *rt) {
    rx_config_t cfg;
    if (!wire_the_module(&requests_module) || rxwire_index_bytes(&g_w) > sizeof rt->index) return false;
    rfx_reset(&rt->st);
    lay_out_slices(rt);
    cfg = (rx_config_t){&g_w,     rt->slices, N_SLICES, rt->queue, QCAP, rt->log, LOG_CAP, rt->index,
                        sizeof rt->index, NULL, 0, RX_VERSIONS_BY_CALL};
    return rx_init(&rt->rx, &cfg);
}

static unsigned submit(uint16_t type, const void *payload, size_t n) {
    ev_t e = rfx_ev(type, payload, n);
    if (!rx_push(&g_live.rx, &e) || !rx_step(&g_live.rx, &g_fx) || g_fx.flags != 0) return 1000;
    return g_fx.n;
}

static unsigned submit_text(uint8_t field, uint32_t owner, const char *text) {
    size_t n = textparts_count(rfx_str(text)), i;
    unsigned facts = 0;
    for (i = 0; i < n; i++) {
        textparts_part_t p = rfx_part(field, owner, text, i);
        facts += submit(REQUESTS_PUT_TEXT, &p, sizeof p);
    }
    return facts;
}

static unsigned create(const char *title, const char *body) {
    requests_open_t o = rfx_open(RFX_MIRA, REQUESTS_FEATURE, (uint16_t)strlen(title), (uint16_t)strlen(body));
    unsigned facts = submit(REQUESTS_OPEN, &o, sizeof o);
    facts += submit_text(REQUESTS_FIELD_TITLE, g_live.st.list.n_requests, title);
    return facts + submit_text(REQUESTS_FIELD_BODY, g_live.st.list.n_requests, body);
}

static void t_the_module_wiring_validates_with_depth_two_and_fan_out_one(ctest_t *t) {
    rxwire_report_t rep;
    CHECK(t, wire_the_module(&requests_module));
    CHECK_EQ_U64(t, rxwire_validate(&g_w, &rep), RXW_OK);
    CHECK_EQ_U64(t, rep.depth, 2);
    CHECK_EQ_U64(t, rep.fanout, 1);
}

static void t_open_through_the_runtime_emits_and_logs_one_fact(ctest_t *t) {
    requests_open_t o = rfx_open(RFX_MIRA, REQUESTS_FEATURE, 5, 0);
    CHECK(t, start(&g_live));
    CHECK_EQ_U64(t, submit(REQUESTS_OPEN, &o, sizeof o), 1);
    CHECK_EQ_U64(t, g_fx.ev[0].h.type, REQUESTS_OPENED);
    CHECK_EQ_U64(t, g_fx.ev[0].h.seq, 1);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_live.rx)), 1);
    CHECK_EQ_U64(t, rx_version(&g_live.rx, REQUESTS_SLICE_LIST), 1);
    CHECK_EQ_U64(t, rx_version(&g_live.rx, REQUESTS_SLICE_BODIES), 1);
    CHECK_EQ_U64(t, rx_version(&g_live.rx, REQUESTS_SLICE_COMMENTS), 0);
    CHECK_EQ_U64(t, rx_version(&g_live.rx, REQUESTS_SLICE_HISTORY), 0);
}

static void t_create_with_title_and_body_fills_the_slices(ctest_t *t) {
    const char *body = rfx_fill(130, 'd');
    CHECK(t, start(&g_live));
    CHECK_EQ_U64(t, create("Export sales by weekday", body), 1 + 1 + 3);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_live.rx)), 5);
    CHECK_EQ_U64(t, requests_count(&g_live.st.list), 1);
    CHECK(t, rfx_str_is(requests_title(&g_live.st.list, 1), "Export sales by weekday"));
    CHECK(t, rfx_str_is(requests_body(&g_live.st.bodies, 1), body));
    CHECK_EQ_U64(t, g_live.st.list.req[0].author, RFX_MIRA);
    CHECK_EQ_U64(t, rx_version(&g_live.rx, REQUESTS_SLICE_LIST), 2);
    CHECK_EQ_U64(t, rx_version(&g_live.rx, REQUESTS_SLICE_BODIES), 4);
}

static void t_a_refused_command_is_a_logged_and_counted_fact(ctest_t *t) {
    requests_edit_t d = rfx_edit(1, RFX_TEO, REQUESTS_EDITS_BODY, 0, 0);
    CHECK(t, start(&g_live));
    CHECK_EQ_U64(t, create("Lamps", ""), 2);
    CHECK_EQ_U64(t, submit(REQUESTS_EDIT, &d, sizeof d), 1);
    CHECK_EQ_U64(t, rfx_reason(&g_fx.ev[0]), REQUESTS_REJECT_NOT_AUTHOR);
    CHECK_EQ_U64(t, g_live.st.list.n_rejected, 1);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_live.rx)), 3);
}

static void run_a_mixed_history(void) {
    requests_comment_t c = rfx_comment(1, RFX_TEO, 4);
    requests_status_t x = rfx_status(1, RFX_TEO, REQUESTS_STATUS_PLANNED, 0);
    requests_edit_t d = rfx_edit(1, RFX_MIRA, REQUESTS_EDITS_TITLE, 6, 0);
    (void)create("Lamps", "Too dim at the bar.");
    (void)create("Door", "");
    (void)submit(REQUESTS_COMMENT, &c, sizeof c);
    (void)submit_text(REQUESTS_FIELD_COMMENT, 1, "Seen");
    (void)submit(REQUESTS_SET_STATUS, &x, sizeof x);
    (void)submit(REQUESTS_SET_STATUS, &x, sizeof x);
    (void)submit(REQUESTS_EDIT, &d, sizeof d);
    (void)submit_text(REQUESTS_FIELD_TITLE, 1, "Lights");
}

static size_t replay_into(runtime_t *rt) {
    elog_it_t it;
    const ev_t *e;
    size_t n = 0;
    if (!start(rt) || !elog_since(rx_log(&g_live.rx), elog_oldest(rx_log(&g_live.rx)), &it)) return 0;
    while ((e = elog_next(&it)) != NULL) {
        if (!rx_push(&rt->rx, e) || !rx_step(&rt->rx, &g_fx) || g_fx.n != 0) return 0;
        n++;
    }
    return n;
}

static void t_replaying_the_log_rebuilds_the_same_slices(ctest_t *t) {
    CHECK(t, start(&g_live));
    run_a_mixed_history();
    CHECK(t, rfx_str_is(requests_title(&g_live.st.list, 1), "Lights"));
    CHECK_EQ_U64(t, g_live.st.list.n_rejected, 1);
    CHECK_EQ_U64(t, replay_into(&g_again), elog_len(rx_log(&g_live.rx)));
    CHECK_EQ_MEM(t, &g_again.st, sizeof g_again.st, &g_live.st, sizeof g_live.st);
    CHECK_EQ_U64(t, elog_len(rx_log(&g_again.rx)), elog_len(rx_log(&g_live.rx)));
}

CTEST_SUITE("requests_rx",
    {"the_module_wiring_validates_with_depth_two_and_fan_out_one",
     t_the_module_wiring_validates_with_depth_two_and_fan_out_one},
    {"open_through_the_runtime_emits_and_logs_one_fact", t_open_through_the_runtime_emits_and_logs_one_fact},
    {"create_with_title_and_body_fills_the_slices", t_create_with_title_and_body_fills_the_slices},
    {"a_refused_command_is_a_logged_and_counted_fact", t_a_refused_command_is_a_logged_and_counted_fact},
    {"replaying_the_log_rebuilds_the_same_slices", t_replaying_the_log_rebuilds_the_same_slices})
