#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/base/hub/tests/hubfx.h"

enum { LOG_CAP = 8 };

static hub_t g_hub;
static _Alignas(64) unsigned char g_mem[1024];
static ev_t g_logged[LOG_CAP], g_signals[LOG_CAP];
static hub_memlog_t g_log = {g_logged, LOG_CAP, 0, g_signals, LOG_CAP, 0, 0};
static hub_sink_t g_sink;
static club_sink_t g_club_sink;
static ev_t g_copies[4];
static const club_module_t *const k_four[] = {&hfx_ledger_module, &hfx_tally_module, &hfx_clock_module,
                                              &hfx_greedy_module};

static bool open_four(void) {
    g_sink = (hub_sink_t){&g_hub, hub_memlog_out(&g_log)};
    g_club_sink = hub_sink(&g_sink);
    memset(g_copies, 0, sizeof g_copies);
    return hub_open(&g_hub, k_four, 4, g_mem, sizeof g_mem, NULL) == HUB_OK;
}

static club_submit_rc_t submit(uint16_t type, uint32_t a, size_t cap, size_t *n) {
    ev_t e = hfx_ev(type, a, 0);
    return g_club_sink.submit(g_club_sink.ctx, &e, g_copies, cap, n);
}

static const hfx_tally_t *tally(void) {
    return hub_slice(&g_hub, HFX_SLICE_TALLY);
}

static void t_ok_copies_every_fact_with_its_payload(ctest_t *t) {
    size_t n = 99;
    CHECK(t, open_four());
    CHECK_EQ_U64(t, submit(HFX_TALLY_ADD, 120, 4, &n), CLUB_SUBMIT_OK);
    CHECK_EQ_U64(t, n, 2);
    CHECK_EQ_U64(t, g_copies[0].h.type, HFX_TALLY_ADDED);
    CHECK_EQ_MEM(t, g_copies[0].p.b, EV_PAYLOAD_BYTES, g_logged[0].p.b, EV_PAYLOAD_BYTES);
    CHECK_EQ_U64(t, hfx_pair(&g_copies[1]).a, 1);
    CHECK_EQ_U64(t, g_log.n_facts, 2);
    CHECK_EQ_U64(t, tally()->total, 120);
}

static void t_more_facts_than_cap_copies_the_first_and_logs_all(ctest_t *t) {
    size_t n = 0;
    CHECK(t, open_four());
    CHECK_EQ_U64(t, submit(HFX_TALLY_ADD, 120, 1, &n), CLUB_SUBMIT_TOO_MANY_FACTS);
    CHECK_EQ_U64(t, n, 2);
    CHECK_EQ_U64(t, g_copies[0].h.type, HFX_TALLY_ADDED);
    CHECK_EQ_U64(t, g_copies[1].h.type, 0);
    CHECK_EQ_U64(t, g_log.n_facts, 2);
}

static void t_no_copy_buffer_with_cap_zero_still_runs(ctest_t *t) {
    ev_t e = hfx_ev(HFX_TALLY_ADD, 5, 0);
    ev_t nothing = hfx_ev(HFX_TALLY_ADD, 0, 0);
    size_t n = 9;
    CHECK(t, open_four());
    CHECK_EQ_U64(t, g_club_sink.submit(g_club_sink.ctx, &e, NULL, 0, &n), CLUB_SUBMIT_TOO_MANY_FACTS);
    CHECK_EQ_U64(t, n, 1);
    CHECK_EQ_U64(t, g_club_sink.submit(g_club_sink.ctx, &nothing, NULL, 0, &n), CLUB_SUBMIT_OK);
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_U64(t, tally()->total, 5);
}

static void t_without_n_facts_or_with_facts_null_and_a_cap_nothing_runs(ctest_t *t) {
    ev_t e = hfx_ev(HFX_TALLY_ADD, 5, 0);
    size_t n = 9;
    CHECK(t, open_four());
    CHECK_EQ_U64(t, g_club_sink.submit(g_club_sink.ctx, &e, g_copies, 4, NULL), CLUB_SUBMIT_FAILED);
    CHECK_EQ_U64(t, g_club_sink.submit(g_club_sink.ctx, &e, NULL, 4, &n), CLUB_SUBMIT_FAILED);
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_U64(t, g_club_sink.submit(g_club_sink.ctx, NULL, NULL, 4, &n), CLUB_SUBMIT_FAILED);
    CHECK_EQ_U64(t, tally()->n_added, 0);
}

static void t_a_null_unknown_or_durable_command_is_a_bad_command(ctest_t *t) {
    size_t n = 9;
    CHECK(t, open_four());
    CHECK_EQ_U64(t, g_club_sink.submit(g_club_sink.ctx, NULL, g_copies, 4, &n), CLUB_SUBMIT_BAD_COMMAND);
    CHECK_EQ_U64(t, n, 0);
    n = 9;
    CHECK_EQ_U64(t, submit(HFX_UNKNOWN, 5, 4, &n), CLUB_SUBMIT_BAD_COMMAND);
    CHECK_EQ_U64(t, n, 0);
    n = 9;
    CHECK_EQ_U64(t, submit(HFX_TALLY_ADDED, 5, 4, &n), CLUB_SUBMIT_BAD_COMMAND);
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_U64(t, g_log.n_facts, 0);
}

static void t_a_hub_that_is_not_ready_fails(ctest_t *t) {
    static hub_t never;
    size_t n = 9;
    hub_sink_t s = {&never, hub_memlog_out(&g_log)};
    club_sink_t sink = hub_sink(&s);
    ev_t e = hfx_ev(HFX_TALLY_ADD, 5, 0);
    CHECK_EQ_U64(t, sink.submit(sink.ctx, &e, g_copies, 4, &n), CLUB_SUBMIT_FAILED);
    CHECK_EQ_U64(t, n, 0);
    s.hub = NULL;
    CHECK_EQ_U64(t, sink.submit(sink.ctx, &e, g_copies, 4, &n), CLUB_SUBMIT_FAILED);
}

static void t_an_out_without_callbacks_fails_and_runs_nothing(ctest_t *t) {
    size_t n = 9;
    CHECK(t, open_four());
    g_sink.out.facts = NULL;
    CHECK_EQ_U64(t, submit(HFX_TALLY_ADD, 5, 4, &n), CLUB_SUBMIT_FAILED);
    g_sink.out = hub_memlog_out(&g_log);
    g_sink.out.signal = NULL;
    CHECK_EQ_U64(t, submit(HFX_TALLY_ADD, 5, 4, &n), CLUB_SUBMIT_FAILED);
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_U64(t, tally()->n_added, 0);
}

static void t_a_log_that_refuses_the_facts_fails_but_counts_them(ctest_t *t) {
    size_t n = 0;
    CHECK(t, open_four());
    g_log.facts_cap = 1;
    CHECK_EQ_U64(t, submit(HFX_TALLY_ADD, 120, 4, &n), CLUB_SUBMIT_FAILED);
    CHECK_EQ_U64(t, n, 2);
    CHECK_EQ_U64(t, g_log.n_facts, 0);
    CHECK_EQ_U64(t, tally()->total, 120);
}

static void t_a_fault_fails_with_the_kept_facts_logged_and_counted(ctest_t *t) {
    size_t n = 0;
    CHECK(t, open_four());
    CHECK_EQ_U64(t, submit(HFX_GREEDY_GO, HFX_GREEDY_MAX_EMIT + 1, 4, &n), CLUB_SUBMIT_FAILED);
    CHECK_EQ_U64(t, n, HFX_GREEDY_MAX_EMIT);
    CHECK_EQ_U64(t, g_log.n_facts, HFX_GREEDY_MAX_EMIT);
}

static void t_signals_go_to_the_sink_output(ctest_t *t) {
    size_t n = 0;
    CHECK(t, open_four());
    CHECK_EQ_U64(t, submit(HFX_LEDGER_NOTE, 3, 4, &n), CLUB_SUBMIT_OK);
    CHECK_EQ_U64(t, n, 1);
    CHECK_EQ_U64(t, g_log.n_signals, 2);
    CHECK_EQ_U64(t, g_signals[0].h.type, HFX_LEDGER_PING);
}

static void t_a_root_command_may_be_submitted(ctest_t *t) {
    club_sync_now_t now = {CLUB_ADAPTER_D1, {0}};
    ev_t e;
    size_t n = 9;
    CHECK(t, open_four());
    CHECK(t, ev_put(&e, &club_root_types[1], &now, sizeof now));
    CHECK_EQ_U64(t, g_club_sink.submit(g_club_sink.ctx, &e, g_copies, 4, &n), CLUB_SUBMIT_OK);
    CHECK_EQ_U64(t, n, 0);
}

static void t_a_tool_submits_through_club_submit_and_reads_the_change(ctest_t *t) {
    static const club_call_t call = {7, 1764964800};
    club_env_t env;
    ev_t e = hfx_ev(HFX_TALLY_ADD, 2000, 0);
    size_t n = 0;
    const hfx_tally_t *seen;
    CHECK(t, open_four());
    env = (club_env_t){hub_slices(&g_hub), g_club_sink, &call};
    CHECK_EQ_U64(t, club_submit(&env, &e, g_copies, 4, &n), CLUB_SUBMIT_OK);
    CHECK_EQ_U64(t, n, 1);
    CHECK_EQ_U64(t, g_copies[0].h.type, HFX_TALLY_REJECTED);
    seen = club_slice(&env, HFX_SLICE_TALLY);
    CHECK_EQ_U64(t, seen->n_rejected, 1);
}

CTEST_SUITE("hub_sink",
    {"ok_copies_every_fact_with_its_payload", t_ok_copies_every_fact_with_its_payload},
    {"more_facts_than_cap_copies_the_first_and_logs_all", t_more_facts_than_cap_copies_the_first_and_logs_all},
    {"no_copy_buffer_with_cap_zero_still_runs", t_no_copy_buffer_with_cap_zero_still_runs},
    {"without_n_facts_or_with_facts_null_and_a_cap_nothing_runs",
     t_without_n_facts_or_with_facts_null_and_a_cap_nothing_runs},
    {"a_null_unknown_or_durable_command_is_a_bad_command", t_a_null_unknown_or_durable_command_is_a_bad_command},
    {"a_hub_that_is_not_ready_fails", t_a_hub_that_is_not_ready_fails},
    {"an_out_without_callbacks_fails_and_runs_nothing", t_an_out_without_callbacks_fails_and_runs_nothing},
    {"a_log_that_refuses_the_facts_fails_but_counts_them", t_a_log_that_refuses_the_facts_fails_but_counts_them},
    {"a_fault_fails_with_the_kept_facts_logged_and_counted", t_a_fault_fails_with_the_kept_facts_logged_and_counted},
    {"signals_go_to_the_sink_output", t_signals_go_to_the_sink_output},
    {"a_root_command_may_be_submitted", t_a_root_command_may_be_submitted},
    {"a_tool_submits_through_club_submit_and_reads_the_change",
     t_a_tool_submits_through_club_submit_and_reads_the_change})
