#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/base/hub/tests/hubfx.h"

static hub_t g_hub;
static _Alignas(64) unsigned char g_mem[1024];
static ev_t g_facts[4], g_signals[2], g_batch[3];
static const club_module_t *const k_three[] = {&hfx_ledger_module, &hfx_tally_module, &hfx_clock_module};

static hub_memlog_t memlog(size_t facts_cap, size_t signals_cap) {
    hub_memlog_t m = {g_facts, facts_cap, 0, g_signals, signals_cap, 0, 0};
    memset(g_facts, 0, sizeof g_facts);
    return m;
}

static void fill_batch(void) {
    g_batch[0] = hfx_ev(HFX_TALLY_ADDED, 1, 1);
    g_batch[1] = hfx_ev(HFX_TALLY_ADDED, 2, 3);
    g_batch[2] = hfx_ev(HFX_TALLY_MILESTONE, 0, 0);
    g_batch[0].h.seq = 500;
    g_batch[1].h.seq = 501;
}

static void t_facts_get_their_one_based_position_as_seq_across_batches(ctest_t *t) {
    hub_memlog_t m = memlog(4, 2);
    hub_out_t out = hub_memlog_out(&m);
    fill_batch();
    CHECK(t, out.facts(out.ctx, g_batch, 2));
    CHECK(t, out.facts(out.ctx, g_batch + 1, 2));
    CHECK_EQ_U64(t, m.n_facts, 4);
    CHECK_EQ_U64(t, g_facts[0].h.seq, 1);
    CHECK_EQ_U64(t, g_facts[1].h.seq, 2);
    CHECK_EQ_U64(t, g_facts[2].h.seq, 3);
    CHECK_EQ_U64(t, g_facts[3].h.seq, 4);
    CHECK_EQ_U64(t, g_facts[3].h.type, HFX_TALLY_MILESTONE);
    CHECK_EQ_MEM(t, g_facts[1].p.b, EV_PAYLOAD_BYTES, g_batch[1].p.b, EV_PAYLOAD_BYTES);
}

static void t_a_batch_that_does_not_fit_stores_none_of_it(ctest_t *t) {
    hub_memlog_t m = memlog(4, 2);
    hub_out_t out = hub_memlog_out(&m);
    fill_batch();
    CHECK(t, out.facts(out.ctx, g_batch, 2));
    CHECK(t, !out.facts(out.ctx, g_batch, 3));
    CHECK_EQ_U64(t, m.n_facts, 2);
    CHECK_EQ_U64(t, g_facts[2].h.type, 0);
    CHECK(t, out.facts(out.ctx, g_batch, 2));
    CHECK_EQ_U64(t, m.n_facts, 4);
}

static void t_a_full_list_makes_the_run_a_sink_error(ctest_t *t) {
    hub_memlog_t m = memlog(1, 2);
    hub_out_t out = hub_memlog_out(&m);
    ev_t add = hfx_ev(HFX_TALLY_ADD, 150, 0);
    CHECK_EQ_U64(t, hub_open(&g_hub, k_three, 3, g_mem, sizeof g_mem, NULL), HUB_OK);
    CHECK_EQ_U64(t, hub_run(&g_hub, &add, &out, NULL), HUB_E_SINK);
    CHECK_EQ_U64(t, m.n_facts, 0);
}

static void t_signals_are_stored_until_full_then_counted_as_lost(ctest_t *t) {
    hub_memlog_t m = memlog(4, 2);
    hub_out_t out = hub_memlog_out(&m);
    ev_t ping = hfx_ev(HFX_LEDGER_PING, 1, 0);
    unsigned i;
    for (i = 0; i < 5; i++) out.signal(out.ctx, &ping);
    CHECK_EQ_U64(t, m.n_signals, 2);
    CHECK_EQ_U64(t, m.signals_lost, 3);
    CHECK_EQ_U64(t, g_signals[1].h.type, HFX_LEDGER_PING);
}

static void t_a_list_without_signal_storage_counts_every_signal_lost(ctest_t *t) {
    hub_memlog_t m = {g_facts, 4, 0, NULL, 0, 0, 0};
    hub_out_t out = hub_memlog_out(&m);
    ev_t note = hfx_ev(HFX_LEDGER_NOTE, 3, 0);
    CHECK_EQ_U64(t, hub_open(&g_hub, k_three, 3, g_mem, sizeof g_mem, NULL), HUB_OK);
    CHECK_EQ_U64(t, hub_run(&g_hub, &note, &out, NULL), HUB_OK);
    CHECK_EQ_U64(t, m.n_facts, 1);
    CHECK_EQ_U64(t, m.signals_lost, 2);
}

static void t_a_null_list_stores_nothing(ctest_t *t) {
    hub_out_t out = hub_memlog_out(NULL);
    hub_memlog_t no_facts = {NULL, 4, 0, NULL, 0, 0, 0};
    hub_out_t out2 = hub_memlog_out(&no_facts);
    fill_batch();
    CHECK(t, !out.facts(out.ctx, g_batch, 1));
    out.signal(out.ctx, &g_batch[0]);
    CHECK(t, !out2.facts(out2.ctx, g_batch, 1));
    CHECK_EQ_U64(t, no_facts.n_facts, 0);
}

static void t_replay_of_the_list_stops_at_the_first_failure(ctest_t *t) {
    hub_memlog_t m = memlog(4, 2);
    const hfx_tally_t *tally;
    fill_batch();
    g_facts[0] = g_batch[0];
    g_facts[1] = hfx_ev(HFX_TALLY_ADD, 9, 0);
    g_facts[2] = g_batch[1];
    m.n_facts = 3;
    CHECK_EQ_U64(t, hub_open(&g_hub, k_three, 3, g_mem, sizeof g_mem, NULL), HUB_OK);
    CHECK_EQ_U64(t, hub_memlog_replay(&g_hub, &m), HUB_E_KIND);
    tally = hub_slice(&g_hub, HFX_SLICE_TALLY);
    CHECK_EQ_U64(t, tally->n_added, 1);
    CHECK_EQ_U64(t, tally->total, 1);
}

static void t_replay_of_the_list_checks_its_arguments(ctest_t *t) {
    static hub_t never;
    hub_memlog_t empty = memlog(4, 2);
    hub_memlog_t broken = {NULL, 4, 2, NULL, 0, 0, 0};
    CHECK_EQ_U64(t, hub_memlog_replay(&never, &empty), HUB_E_NOT_READY);
    CHECK_EQ_U64(t, hub_memlog_replay(NULL, &empty), HUB_E_NOT_READY);
    CHECK_EQ_U64(t, hub_open(&g_hub, k_three, 3, g_mem, sizeof g_mem, NULL), HUB_OK);
    CHECK_EQ_U64(t, hub_memlog_replay(&g_hub, NULL), HUB_E_ARG);
    CHECK_EQ_U64(t, hub_memlog_replay(&g_hub, &broken), HUB_E_ARG);
    CHECK_EQ_U64(t, hub_memlog_replay(&g_hub, &empty), HUB_OK);
}

CTEST_SUITE("hub_memlog",
    {"facts_get_their_one_based_position_as_seq_across_batches",
     t_facts_get_their_one_based_position_as_seq_across_batches},
    {"a_batch_that_does_not_fit_stores_none_of_it", t_a_batch_that_does_not_fit_stores_none_of_it},
    {"a_full_list_makes_the_run_a_sink_error", t_a_full_list_makes_the_run_a_sink_error},
    {"signals_are_stored_until_full_then_counted_as_lost", t_signals_are_stored_until_full_then_counted_as_lost},
    {"a_list_without_signal_storage_counts_every_signal_lost",
     t_a_list_without_signal_storage_counts_every_signal_lost},
    {"a_null_list_stores_nothing", t_a_null_list_stores_nothing},
    {"replay_of_the_list_stops_at_the_first_failure", t_replay_of_the_list_stops_at_the_first_failure},
    {"replay_of_the_list_checks_its_arguments", t_replay_of_the_list_checks_its_arguments})
