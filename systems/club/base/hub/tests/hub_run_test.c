#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/base/hub/tests/hubfx.h"

static hub_t g_hub;
static _Alignas(64) unsigned char g_mem[1024];
static hfx_rec_t g_rec;
static const club_module_t *const k_three[] = {&hfx_ledger_module, &hfx_tally_module, &hfx_clock_module};
static const club_module_t *const k_greedy[] = {&hfx_greedy_module};

static bool open_three(void) {
    memset(&g_rec, 0, sizeof g_rec);
    return hub_open(&g_hub, k_three, 3, g_mem, sizeof g_mem, NULL) == HUB_OK;
}

static hub_rc_t run(uint16_t type, uint32_t a, hub_ran_t *ran) {
    ev_t e = hfx_ev(type, a, 0);
    hub_out_t out = hfx_rec_out(&g_rec);
    return hub_run(&g_hub, &e, &out, ran);
}

static const hfx_tally_t *tally(void) {
    return hub_slice(&g_hub, HFX_SLICE_TALLY);
}

static bool ran_is(const hub_ran_t *ran, unsigned facts, unsigned signals, unsigned flags) {
    return ran->facts == facts && ran->signals == signals && ran->flags == flags && ran->reserved == 0;
}

static void t_facts_arrive_in_one_batch_in_emission_order(ctest_t *t) {
    hub_ran_t ran;
    CHECK(t, open_three());
    CHECK_EQ_U64(t, run(HFX_TALLY_ADD, 150, &ran), HUB_OK);
    CHECK(t, ran_is(&ran, 2, 0, 0));
    CHECK_EQ_U64(t, g_rec.fact_calls, 1);
    CHECK_EQ_U64(t, g_rec.signal_calls, 0);
    CHECK_EQ_U64(t, g_rec.n, 2);
    CHECK_EQ_U64(t, g_rec.types[0], HFX_TALLY_ADDED);
    CHECK_EQ_U64(t, g_rec.pairs[0].b, 150);
    CHECK_EQ_U64(t, g_rec.types[1], HFX_TALLY_MILESTONE);
    CHECK_EQ_U64(t, g_rec.pairs[1].a, 1);
    CHECK_EQ_U64(t, tally()->total, 150);
    CHECK_EQ_U64(t, tally()->hundreds, 1);
}

static void t_a_command_that_changes_nothing_calls_neither_callback(ctest_t *t) {
    hub_ran_t ran;
    CHECK(t, open_three());
    CHECK_EQ_U64(t, run(HFX_TALLY_ADD, 0, &ran), HUB_OK);
    CHECK(t, ran_is(&ran, 0, 0, 0));
    CHECK_EQ_U64(t, run(HFX_LEDGER_NOTE, 7, &ran), HUB_OK);
    memset(&g_rec, 0, sizeof g_rec);
    CHECK_EQ_U64(t, run(HFX_LEDGER_NOTE, 7, &ran), HUB_OK);
    CHECK(t, ran_is(&ran, 0, 0, 0));
    CHECK_EQ_U64(t, g_rec.fact_calls + g_rec.signal_calls, 0);
}

static void t_facts_are_handed_over_before_signals_emitted_earlier(ctest_t *t) {
    hub_ran_t ran;
    CHECK(t, open_three());
    CHECK_EQ_U64(t, run(HFX_LEDGER_NOTE, 7, &ran), HUB_OK);
    CHECK(t, ran_is(&ran, 1, 2, 0));
    CHECK_EQ_U64(t, g_rec.n, 3);
    CHECK(t, g_rec.fact[0] && g_rec.types[0] == HFX_LEDGER_NOTED);
    CHECK(t, !g_rec.fact[1] && g_rec.types[1] == HFX_LEDGER_PING);
    CHECK(t, !g_rec.fact[2] && g_rec.types[2] == HFX_LEDGER_ECHO);
    CHECK_EQ_U64(t, g_rec.pairs[2].b, 1);
}

static void t_a_signal_nobody_consumes_arrives_through_signal(ctest_t *t) {
    ev_t tick = hfx_tick(6000);
    hub_out_t out = hfx_rec_out(&g_rec);
    club_net_wanted_t wanted;
    hub_ran_t ran;
    CHECK(t, open_three());
    CHECK_EQ_U64(t, hub_run(&g_hub, &tick, &out, &ran), HUB_OK);
    CHECK(t, ran_is(&ran, 1, 1, 0));
    CHECK_EQ_U64(t, g_rec.last_signal.h.type, CLUB_NET_WANTED);
    memcpy(&wanted, g_rec.last_signal.p.b, sizeof wanted);
    CHECK_EQ_U64(t, wanted.call, 100);
}

static void t_a_tick_reactor_emits_once_per_new_minute(ctest_t *t) {
    static const int64_t times[] = {6000, 6059, 6060};
    hub_out_t out = hfx_rec_out(&g_rec);
    const hfx_clock_t *clock;
    ev_t tick;
    size_t i;
    CHECK(t, open_three());
    for (i = 0; i < 3; i++) {
        tick = hfx_tick(times[i]);
        CHECK_EQ_U64(t, hub_run(&g_hub, &tick, &out, NULL), HUB_OK);
    }
    clock = hub_slice(&g_hub, HFX_SLICE_CLOCK);
    CHECK_EQ_U64(t, clock->minute, 101);
    CHECK_EQ_U64(t, clock->n_minutes, 2);
    CHECK_EQ_U64(t, g_rec.fact_calls, 2);
    CHECK_EQ_U64(t, g_rec.signal_calls, 2);
}

static void t_a_durable_input_is_a_kind_error_and_runs_nothing(ctest_t *t) {
    hub_ran_t ran;
    CHECK(t, open_three());
    CHECK_EQ_U64(t, run(HFX_TALLY_ADDED, 5, &ran), HUB_E_KIND);
    CHECK(t, ran_is(&ran, 0, 0, 0));
    CHECK_EQ_U64(t, tally()->n_added, 0);
    CHECK_EQ_U64(t, run(CLUB_CALLED, 1, NULL), HUB_E_KIND);
    CHECK_EQ_U64(t, g_rec.fact_calls + g_rec.signal_calls, 0);
}

static void t_an_unknown_type_is_a_type_error(ctest_t *t) {
    CHECK(t, open_three());
    CHECK_EQ_U64(t, run(HFX_UNKNOWN, 5, NULL), HUB_E_TYPE);
    CHECK_EQ_U64(t, run(HFX_GREEDY_GO, 1, NULL), HUB_E_TYPE);
    CHECK_EQ_U64(t, g_rec.fact_calls + g_rec.signal_calls, 0);
}

static void t_the_input_version_is_not_checked(ctest_t *t) {
    ev_t e = hfx_ev(HFX_TALLY_ADD, 40, 0);
    hub_out_t out = hfx_rec_out(&g_rec);
    CHECK(t, open_three());
    e.h.ver = 9;
    CHECK_EQ_U64(t, hub_run(&g_hub, &e, &out, NULL), HUB_OK);
    CHECK_EQ_U64(t, tally()->total, 40);
}

static void t_facts_the_caller_refuses_give_sink_error_and_no_signal(ctest_t *t) {
    hub_ran_t ran;
    CHECK(t, open_three());
    g_rec.refuse = true;
    CHECK_EQ_U64(t, run(HFX_LEDGER_NOTE, 7, &ran), HUB_E_SINK);
    CHECK(t, ran_is(&ran, 1, 0, 0));
    CHECK_EQ_U64(t, g_rec.fact_calls, 1);
    CHECK_EQ_U64(t, g_rec.signal_calls, 0);
    CHECK_EQ_U64(t, ((const hfx_ledger_t *)hub_slice(&g_hub, HFX_SLICE_LEDGER))->n_notes, 1);
}

static void t_a_reactor_over_its_max_emit_is_a_fault_with_the_kept_facts(ctest_t *t) {
    hub_ran_t ran;
    memset(&g_rec, 0, sizeof g_rec);
    CHECK_EQ_U64(t, hub_open(&g_hub, k_greedy, 1, g_mem, sizeof g_mem, NULL), HUB_OK);
    CHECK_EQ_U64(t, run(HFX_GREEDY_GO, HFX_GREEDY_MAX_EMIT + 1, &ran), HUB_E_FAULT);
    CHECK(t, ran_is(&ran, HFX_GREEDY_MAX_EMIT, 0, RX_F_EMIT_OVERFLOW));
    CHECK_EQ_U64(t, g_rec.fact_calls, 1);
    CHECK_EQ_U64(t, g_rec.n, HFX_GREEDY_MAX_EMIT);
    CHECK_EQ_U64(t, g_rec.pairs[1].a, 2);
    CHECK_EQ_U64(t, ((const hfx_greedy_t *)hub_slice(&g_hub, HFX_SLICE_GREEDY))->n_done, 2);
    CHECK_EQ_U64(t, run(HFX_GREEDY_GO, HFX_GREEDY_MAX_EMIT, &ran), HUB_OK);
    CHECK(t, ran_is(&ran, HFX_GREEDY_MAX_EMIT, 0, 0));
}

static void t_a_hub_that_was_never_opened_is_not_ready(ctest_t *t) {
    static hub_t never;
    ev_t e = hfx_ev(HFX_TALLY_ADD, 1, 0);
    hub_out_t out = hfx_rec_out(&g_rec);
    hub_ran_t ran;
    memset(&ran, 0x5A, sizeof ran);
    CHECK_EQ_U64(t, hub_run(&never, &e, &out, &ran), HUB_E_NOT_READY);
    CHECK(t, ran_is(&ran, 0, 0, 0));
    CHECK_EQ_U64(t, hub_run(NULL, &e, &out, NULL), HUB_E_NOT_READY);
    CHECK_EQ_U64(t, hub_run(&never, NULL, NULL, NULL), HUB_E_NOT_READY);
}

static void t_null_input_out_or_callbacks_are_argument_errors(ctest_t *t) {
    ev_t e = hfx_ev(HFX_TALLY_ADD, 1, 0);
    hub_out_t out = hfx_rec_out(&g_rec);
    CHECK(t, open_three());
    CHECK_EQ_U64(t, hub_run(&g_hub, NULL, &out, NULL), HUB_E_ARG);
    CHECK_EQ_U64(t, hub_run(&g_hub, &e, NULL, NULL), HUB_E_ARG);
    out.facts = NULL;
    CHECK_EQ_U64(t, hub_run(&g_hub, &e, &out, NULL), HUB_E_ARG);
    out = hfx_rec_out(&g_rec);
    out.signal = NULL;
    CHECK_EQ_U64(t, hub_run(&g_hub, &e, &out, NULL), HUB_E_ARG);
    CHECK_EQ_U64(t, tally()->n_added, 0);
}

static void t_a_root_command_nobody_consumes_runs_and_changes_nothing(ctest_t *t) {
    ev_t e;
    club_sync_now_t now = {CLUB_ADAPTER_ICASH, {0}};
    hub_out_t out = hfx_rec_out(&g_rec);
    hub_ran_t ran;
    CHECK(t, open_three());
    CHECK(t, ev_put(&e, &club_root_types[1], &now, sizeof now));
    CHECK_EQ_U64(t, hub_run(&g_hub, &e, &out, &ran), HUB_OK);
    CHECK(t, ran_is(&ran, 0, 0, 0));
}

CTEST_SUITE("hub_run",
    {"facts_arrive_in_one_batch_in_emission_order", t_facts_arrive_in_one_batch_in_emission_order},
    {"a_command_that_changes_nothing_calls_neither_callback", t_a_command_that_changes_nothing_calls_neither_callback},
    {"facts_are_handed_over_before_signals_emitted_earlier", t_facts_are_handed_over_before_signals_emitted_earlier},
    {"a_signal_nobody_consumes_arrives_through_signal", t_a_signal_nobody_consumes_arrives_through_signal},
    {"a_tick_reactor_emits_once_per_new_minute", t_a_tick_reactor_emits_once_per_new_minute},
    {"a_durable_input_is_a_kind_error_and_runs_nothing", t_a_durable_input_is_a_kind_error_and_runs_nothing},
    {"an_unknown_type_is_a_type_error", t_an_unknown_type_is_a_type_error},
    {"the_input_version_is_not_checked", t_the_input_version_is_not_checked},
    {"facts_the_caller_refuses_give_sink_error_and_no_signal",
     t_facts_the_caller_refuses_give_sink_error_and_no_signal},
    {"a_reactor_over_its_max_emit_is_a_fault_with_the_kept_facts",
     t_a_reactor_over_its_max_emit_is_a_fault_with_the_kept_facts},
    {"a_hub_that_was_never_opened_is_not_ready", t_a_hub_that_was_never_opened_is_not_ready},
    {"null_input_out_or_callbacks_are_argument_errors", t_null_input_out_or_callbacks_are_argument_errors},
    {"a_root_command_nobody_consumes_runs_and_changes_nothing",
     t_a_root_command_nobody_consumes_runs_and_changes_nothing})
