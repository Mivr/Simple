#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/base/hub/tests/hubfx.h"

enum { LOG_CAP = 64, SIGNAL_CAP = 32, CMD = HGEN_FIRST_ID, SIG = HGEN_FIRST_ID + 1, FACT = HGEN_FIRST_ID + 3 };

static hub_t g_live, g_again;
static _Alignas(64) unsigned char g_live_mem[1024], g_again_mem[1024];
static ev_t g_facts[LOG_CAP], g_signals[SIGNAL_CAP];
static hub_memlog_t g_log = {g_facts, LOG_CAP, 0, g_signals, SIGNAL_CAP, 0, 0};
static hfx_rec_t g_rec;
static const club_module_t *const k_three[] = {&hfx_ledger_module, &hfx_tally_module, &hfx_clock_module};
static const uint8_t k_slices[] = {HFX_SLICE_LEDGER, HFX_SLICE_CLOCK, HFX_SLICE_TALLY};

static bool open_both(void) {
    memset(g_live_mem, 0x11, sizeof g_live_mem);
    memset(g_again_mem, 0x77, sizeof g_again_mem);
    return hub_open(&g_live, k_three, 3, g_live_mem, sizeof g_live_mem, NULL) == HUB_OK &&
           hub_open(&g_again, k_three, 3, g_again_mem, sizeof g_again_mem, NULL) == HUB_OK;
}

static unsigned run_live(const ev_t *e) {
    hub_out_t out = hub_memlog_out(&g_log);
    return hub_run(&g_live, e, &out, NULL) == HUB_OK ? 1u : 0u;
}

static unsigned run_pair(uint16_t type, uint32_t a) {
    ev_t e = hfx_ev(type, a, 0);
    return run_live(&e);
}

static unsigned run_tick(int64_t now) {
    ev_t e = hfx_tick(now);
    return run_live(&e);
}

static unsigned run_a_mixed_history(void) {
    unsigned ok = run_pair(HFX_TALLY_ADD, 60);
    ok += run_pair(HFX_LEDGER_NOTE, 1);
    ok += run_pair(HFX_TALLY_ADD, 90);
    ok += run_tick(6000);
    ok += run_pair(HFX_TALLY_ADD, 2000);
    ok += run_pair(HFX_TALLY_ADD, 0);
    ok += run_pair(HFX_LEDGER_NOTE, 1);
    ok += run_tick(6030);
    ok += run_pair(HFX_LEDGER_NOTE, 2);
    ok += run_tick(6120);
    return ok;
}

static bool slices_identical(void) {
    size_t i;
    for (i = 0; i < sizeof k_slices; i++) {
        size_t n = hub_slice_bytes(&g_live, k_slices[i]);
        if (n == 0 || n != hub_slice_bytes(&g_again, k_slices[i])) return false;
        if (memcmp(hub_slice(&g_live, k_slices[i]), hub_slice(&g_again, k_slices[i]), n) != 0) return false;
    }
    return true;
}

static void t_replaying_the_facts_of_a_run_gives_byte_identical_slices(ctest_t *t) {
    const hfx_tally_t *tally;
    g_log.n_facts = 0;
    CHECK(t, open_both());
    CHECK_EQ_U64(t, run_a_mixed_history(), 10);
    CHECK_EQ_U64(t, g_log.n_facts, 8);
    CHECK_EQ_U64(t, g_log.n_signals, 6);
    tally = hub_slice(&g_live, HFX_SLICE_TALLY);
    CHECK_EQ_U64(t, tally->total, 150);
    CHECK_EQ_U64(t, tally->n_rejected, 1);
    CHECK(t, !slices_identical());
    CHECK_EQ_U64(t, hub_memlog_replay(&g_again, &g_log), HUB_OK);
    CHECK(t, slices_identical());
}

static void t_replay_produces_no_fact_and_hands_nothing_over(ctest_t *t) {
    hub_out_t out = hfx_rec_out(&g_rec);
    ev_t add = hfx_ev(HFX_TALLY_ADD, 5, 0);
    const hfx_ledger_t *ledger;
    g_log.n_facts = 0;
    CHECK(t, open_both());
    CHECK_EQ_U64(t, run_pair(HFX_LEDGER_NOTE, 3), 1);
    CHECK_EQ_U64(t, g_log.n_facts, 1);
    CHECK_EQ_U64(t, hub_memlog_replay(&g_again, &g_log), HUB_OK);
    CHECK_EQ_U64(t, hub_memlog_replay(&g_again, &g_log), HUB_OK);
    ledger = hub_slice(&g_again, HFX_SLICE_LEDGER);
    CHECK_EQ_U64(t, ledger->n_notes, 2);
    memset(&g_rec, 0, sizeof g_rec);
    CHECK_EQ_U64(t, hub_run(&g_again, &add, &out, NULL), HUB_OK);
    CHECK_EQ_U64(t, g_rec.n, 1);
    CHECK_EQ_U64(t, g_rec.types[0], HFX_TALLY_ADDED);
    CHECK_EQ_U64(t, g_rec.signal_calls, 0);
}

static void t_a_reactor_that_turns_a_fact_into_a_signal_shows_nothing_on_replay(ctest_t *t) {
    ev_t noted = hfx_ev(HFX_LEDGER_NOTED, 4, 0);
    ev_t tick = hfx_tick(60);
    hub_out_t out = hfx_rec_out(&g_rec);
    CHECK(t, open_both());
    memset(&g_rec, 0, sizeof g_rec);
    CHECK_EQ_U64(t, hub_replay(&g_again, &noted), HUB_OK);
    CHECK_EQ_U64(t, hub_run(&g_again, &tick, &out, NULL), HUB_OK);
    CHECK_EQ_U64(t, g_rec.signal_calls, 1);
    CHECK_EQ_U64(t, g_rec.last_signal.h.type, CLUB_NET_WANTED);
}

static void t_replay_refuses_ephemeral_and_unknown_types(ctest_t *t) {
    ev_t add = hfx_ev(HFX_TALLY_ADD, 5, 0);
    ev_t unknown = hfx_ev(HFX_UNKNOWN, 5, 0);
    ev_t tick = hfx_tick(60);
    CHECK(t, open_both());
    CHECK_EQ_U64(t, hub_replay(&g_again, &add), HUB_E_KIND);
    CHECK_EQ_U64(t, hub_replay(&g_again, &tick), HUB_E_KIND);
    CHECK_EQ_U64(t, hub_replay(&g_again, &unknown), HUB_E_TYPE);
    CHECK_EQ_U64(t, hub_replay(&g_again, NULL), HUB_E_ARG);
    CHECK_EQ_U64(t, ((const hfx_tally_t *)hub_slice(&g_again, HFX_SLICE_TALLY))->n_added, 0);
}

static void t_replay_on_a_hub_that_is_not_ready_is_refused(ctest_t *t) {
    static hub_t never;
    ev_t added = hfx_ev(HFX_TALLY_ADDED, 5, 5);
    CHECK_EQ_U64(t, hub_replay(&never, &added), HUB_E_NOT_READY);
    CHECK_EQ_U64(t, hub_replay(NULL, &added), HUB_E_NOT_READY);
    CHECK_EQ_U64(t, hub_replay(&never, NULL), HUB_E_NOT_READY);
}

static void t_club_called_replays_as_a_fact_without_consumers(ctest_t *t) {
    club_called_t called = {7, 1, 2, 1764964800};
    ev_t e;
    CHECK(t, open_both());
    CHECK(t, ev_put(&e, &club_root_types[3], &called, sizeof called));
    CHECK_EQ_U64(t, hub_replay(&g_again, &e), HUB_OK);
    CHECK(t, slices_identical());
}

static void emit_two_signals(const void *const *slices, const ev_t *e, rx_emit_t *out) {
    ev_t s = hfx_ev(SIG, 1, 0);
    (void)slices;
    (void)e;
    (void)rx_emit(out, &s);
    (void)rx_emit(out, &s);
}

static void t_replay_ignores_fault_flags_of_reactors_to_facts(ctest_t *t) {
    static hub_t h;
    club_fold_t *f;
    club_reactor_t *r;
    ev_t fact = hfx_ev(FACT, 1, 0);
    hgen_reset();
    hgen_types(hgen_module(0), 4, CMD, EV_EPHEMERAL)[3].cls = EV_DURABLE;
    f = hgen_folds(hgen_module(0), 1, 0);
    f->in = hgen_same_ids(FACT);
    f->n_in = 1;
    r = hgen_reactors(hgen_module(1), 1);
    r->fn = emit_two_signals;
    r->in = f->in;
    r->n_in = 1;
    r->emits = hgen_same_ids(SIG);
    r->n_emits = 1;
    r->max_emit = 1;
    CHECK_EQ_U64(t, hgen_open(&h, 2, NULL), HUB_OK);
    CHECK_EQ_U64(t, hub_replay(&h, &fact), HUB_OK);
}

CTEST_SUITE("hub_replay",
    {"replaying_the_facts_of_a_run_gives_byte_identical_slices",
     t_replaying_the_facts_of_a_run_gives_byte_identical_slices},
    {"replay_produces_no_fact_and_hands_nothing_over", t_replay_produces_no_fact_and_hands_nothing_over},
    {"a_fact_turned_into_a_signal_shows_nothing_on_replay",
     t_a_reactor_that_turns_a_fact_into_a_signal_shows_nothing_on_replay},
    {"replay_refuses_ephemeral_and_unknown_types", t_replay_refuses_ephemeral_and_unknown_types},
    {"replay_on_a_hub_that_is_not_ready_is_refused", t_replay_on_a_hub_that_is_not_ready_is_refused},
    {"club_called_replays_as_a_fact_without_consumers", t_club_called_replays_as_a_fact_without_consumers},
    {"replay_ignores_fault_flags_of_reactors_to_facts", t_replay_ignores_fault_flags_of_reactors_to_facts})
