#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/base/hub/tests/hubfx.h"

enum { CMD = HGEN_FIRST_ID, SIG = HGEN_FIRST_ID + 1, MID = HGEN_FIRST_ID + 2, FACT = HGEN_FIRST_ID + 3 };

static hub_t g_hub;
static _Alignas(64) unsigned char g_mem[1024];
static const club_module_t *const k_three[] = {&hfx_ledger_module, &hfx_tally_module, &hfx_clock_module};

static hub_rc_t open_gen(size_t n, hub_report_t *r) {
    memset(r, 0x5A, sizeof *r);
    return hgen_open(&g_hub, n, r);
}

static bool refused(hub_rc_t rc, uint16_t module, size_t n) {
    hub_report_t r;
    return open_gen(n, &r) == rc && r.rc == rc && r.module == module && hub_type(&g_hub, CLUB_TICK) == NULL;
}

static void declare_four_types(void) {
    ev_type_t *rows = hgen_types(hgen_module(0), 4, CMD, EV_EPHEMERAL);
    rows[3].cls = EV_DURABLE;
}

static club_reactor_t *reactor(size_t module, uint16_t in, uint16_t emits, uint8_t max_emit, uint8_t rank) {
    club_reactor_t *r = hgen_reactors(hgen_module(module), 1);
    r->in = hgen_same_ids(in);
    r->n_in = 1;
    r->emits = hgen_same_ids(emits);
    r->n_emits = 1;
    r->max_emit = max_emit;
    r->rank = rank;
    return r;
}

static void t_a_slice_of_zero_bytes_is_refused(ctest_t *t) {
    hgen_reset();
    hgen_folds(hgen_module(2), 2, 0)[1].bytes = 0;
    CHECK(t, refused(HUB_E_SLICE_BYTES, 2, 3));
    CHECK_EQ_U64(t, hub_memory_bytes(hgen_modules(), 3), 0);
}

static void t_a_type_declared_twice_in_one_module_names_that_module(ctest_t *t) {
    ev_type_t *rows;
    hgen_reset();
    rows = hgen_types(hgen_module(1), 3, CMD, EV_EPHEMERAL);
    rows[2].id = rows[0].id;
    CHECK(t, refused(HUB_E_TYPE_TWICE, 1, 2));
}

static void t_a_type_declared_by_two_modules_names_the_later_one(ctest_t *t) {
    hgen_reset();
    hgen_types(hgen_module(0), 3, CMD, EV_EPHEMERAL);
    hgen_types(hgen_module(1), 1, FACT + 10, EV_EPHEMERAL);
    hgen_types(hgen_module(2), 1, SIG, EV_DURABLE);
    CHECK(t, refused(HUB_E_TYPE_TWICE, 2, 3));
}

static void t_two_folds_on_one_slice_name_the_owner_of_the_later_fold(ctest_t *t) {
    hgen_reset();
    hgen_folds(hgen_module(0), 1, 5);
    hgen_folds(hgen_module(1), 1, 6);
    hgen_folds(hgen_module(2), 1, 5);
    CHECK(t, refused(HUB_E_SLICE_TWICE, 2, 3));
    hgen_reset();
    hgen_folds(hgen_module(0), 2, 5)[1].slice = 5;
    CHECK(t, refused(HUB_E_SLICE_TWICE, 0, 1));
}

static void t_reading_a_slice_no_fold_writes_is_refused(ctest_t *t) {
    club_reactor_t *r;
    hgen_reset();
    hgen_folds(hgen_module(0), 1, 0);
    r = hgen_reactors(hgen_module(1), 1);
    r->reads = hgen_same_slices(3);
    r->n_reads = 1;
    CHECK(t, refused(HUB_E_NO_SLICE, 1, 2));
}

static void t_a_reactor_turning_a_fact_into_a_fact_is_refused(ctest_t *t) {
    club_fold_t *f;
    hgen_reset();
    hgen_types(hgen_module(0), 4, CMD, EV_DURABLE);
    f = hgen_folds(hgen_module(0), 1, 0);
    f->in = hgen_run_of_ids(CMD);
    f->n_in = 4;
    reactor(1, MID, FACT, 1, CLUB_RANK_DOMAIN);
    CHECK(t, refused(HUB_E_FACT_FROM_FACT, 1, 2));
}

static void t_a_reactor_turning_a_fact_into_a_signal_is_accepted(ctest_t *t) {
    club_fold_t *f;
    hub_report_t r;
    hgen_reset();
    declare_four_types();
    f = hgen_folds(hgen_module(0), 1, 0);
    f->in = hgen_same_ids(FACT);
    f->n_in = 1;
    reactor(1, FACT, SIG, 1, CLUB_RANK_DOMAIN);
    CHECK_EQ_U64(t, open_gen(2, &r), HUB_OK);
}

static void t_a_rank_cycle_is_a_wiring_error_with_the_rxwire_report(ctest_t *t) {
    hub_report_t r;
    hgen_reset();
    declare_four_types();
    reactor(1, CMD, SIG, 1, CLUB_RANK_DOMAIN);
    reactor(2, SIG, MID, 1, CLUB_RANK_DOMAIN);
    hgen_reactors(hgen_module(3), 1);
    CHECK_EQ_U64(t, open_gen(4, &r), HUB_E_WIRING);
    CHECK_EQ_U64(t, r.rc, HUB_E_WIRING);
    CHECK_EQ_U64(t, r.wiring.err, RXW_RANK_CYCLE);
    CHECK_EQ_U64(t, r.wiring.type, SIG);
    CHECK_EQ_U64(t, r.wiring.other, 0);
    CHECK_EQ_U64(t, r.wiring.reactor, 1);
    CHECK_EQ_U64(t, r.module, 2);
}

static void t_a_fact_nobody_folds_is_a_wiring_error(ctest_t *t) {
    hub_report_t r;
    hgen_reset();
    declare_four_types();
    reactor(1, CMD, FACT, 1, CLUB_RANK_DOMAIN);
    CHECK_EQ_U64(t, open_gen(2, &r), HUB_E_WIRING);
    CHECK_EQ_U64(t, r.wiring.err, RXW_NO_CONSUMER);
    CHECK_EQ_U64(t, r.wiring.type, FACT);
    CHECK_EQ_U64(t, r.module, 1);
}

static void t_a_fold_of_an_undeclared_type_names_the_fold_owner(ctest_t *t) {
    club_fold_t *f;
    hub_report_t r;
    hgen_reset();
    declare_four_types();
    hgen_folds(hgen_module(1), 1, 0);
    f = hgen_folds(hgen_module(2), 1, 1);
    f->in = hgen_same_ids(FACT + 40);
    f->n_in = 1;
    CHECK_EQ_U64(t, open_gen(3, &r), HUB_E_WIRING);
    CHECK_EQ_U64(t, r.wiring.err, RXW_UNDECLARED_TYPE);
    CHECK_EQ_U64(t, r.wiring.fold, 1);
    CHECK_EQ_U64(t, r.module, 2);
}

static void t_a_reactor_over_the_emit_bound_is_a_wiring_error(ctest_t *t) {
    hub_report_t r;
    hgen_reset();
    declare_four_types();
    reactor(0, CMD, SIG, RX_MAX_EMIT + 1, CLUB_RANK_DOMAIN);
    CHECK_EQ_U64(t, open_gen(1, &r), HUB_E_WIRING);
    CHECK_EQ_U64(t, r.wiring.err, RXW_EMIT_BOUND);
    CHECK_EQ_U64(t, r.module, 0);
}

static void reactors_on(uint16_t in, size_t n, uint8_t max_emit) {
    size_t i;
    for (i = 0; i < n; i++) reactor(1 + i, in, SIG, max_emit, CLUB_RANK_SYNC);
}

static void t_fanout_of_exactly_32_opens(ctest_t *t) {
    hub_report_t r;
    hgen_reset();
    declare_four_types();
    reactors_on(CMD, 4, 8);
    CHECK_EQ_U64(t, open_gen(5, &r), HUB_OK);
}

static void t_fanout_of_33_is_refused_and_names_the_input_type(ctest_t *t) {
    hub_report_t r;
    hgen_reset();
    declare_four_types();
    reactors_on(CMD, 4, 8);
    reactor(5, CMD, SIG, 1, CLUB_RANK_SYNC);
    CHECK_EQ_U64(t, open_gen(6, &r), HUB_E_FANOUT);
    CHECK_EQ_U64(t, r.wiring.type, CMD);
    CHECK_EQ_U64(t, r.wiring.err, RXW_OK);
    CHECK_EQ_U64(t, r.module, 0);
}

static void t_a_tick_fanout_of_33_names_club_tick_and_no_module(ctest_t *t) {
    hub_report_t r;
    hgen_reset();
    declare_four_types();
    reactors_on(CLUB_TICK, 4, 8);
    CHECK_EQ_U64(t, open_gen(5, &r), HUB_OK);
    hgen_reset();
    declare_four_types();
    reactors_on(CLUB_TICK, 4, 8);
    reactor(5, CLUB_TICK, SIG, 1, CLUB_RANK_SYNC);
    CHECK_EQ_U64(t, open_gen(6, &r), HUB_E_FANOUT);
    CHECK_EQ_U64(t, r.wiring.type, CLUB_TICK);
    CHECK_EQ_U64(t, r.module, HUB_NO_MODULE);
}

static void chain(uint8_t first, uint8_t second) {
    hgen_reset();
    declare_four_types();
    reactor(1, CMD, MID, first, CLUB_RANK_DOMAIN);
    reactor(2, MID, SIG, second, CLUB_RANK_SYNC);
}

static void t_fanout_counts_the_whole_cascade_of_an_input(ctest_t *t) {
    hub_report_t r;
    chain(8, 3);
    CHECK_EQ_U64(t, open_gen(3, &r), HUB_OK);
    chain(8, 4);
    CHECK_EQ_U64(t, open_gen(3, &r), HUB_E_FANOUT);
    CHECK_EQ_U64(t, r.wiring.type, CMD);
}

static void t_exactly_hub_memory_bytes_opens_and_one_byte_less_is_refused(ctest_t *t) {
    hub_report_t r;
    size_t need = hub_memory_bytes(k_three, 3);
    CHECK_EQ_U64(t, need, 3 * HUB_SLICE_ALIGN);
    CHECK_EQ_U64(t, hub_open(&g_hub, k_three, 3, g_mem, need, &r), HUB_OK);
    CHECK_EQ_U64(t, hub_open(&g_hub, k_three, 3, g_mem, need - 1, &r), HUB_E_MEMORY);
    CHECK_EQ_U64(t, r.rc, HUB_E_MEMORY);
    CHECK_EQ_U64(t, r.module, HUB_NO_MODULE);
    CHECK(t, hub_slice(&g_hub, HFX_SLICE_TALLY) == NULL);
}

static void t_a_type_twice_is_reported_before_a_slice_twice(ctest_t *t) {
    hgen_reset();
    hgen_folds(hgen_module(0), 1, 5);
    hgen_folds(hgen_module(1), 1, 5);
    hgen_types(hgen_module(1), 1, CMD, EV_EPHEMERAL);
    hgen_types(hgen_module(2), 1, CMD, EV_EPHEMERAL);
    CHECK(t, refused(HUB_E_TYPE_TWICE, 2, 3));
}

CTEST_SUITE("hub_checks",
    {"a_slice_of_zero_bytes_is_refused", t_a_slice_of_zero_bytes_is_refused},
    {"a_type_declared_twice_in_one_module_names_that_module", t_a_type_declared_twice_in_one_module_names_that_module},
    {"a_type_declared_by_two_modules_names_the_later_one", t_a_type_declared_by_two_modules_names_the_later_one},
    {"two_folds_on_one_slice_name_the_owner_of_the_later_fold",
     t_two_folds_on_one_slice_name_the_owner_of_the_later_fold},
    {"reading_a_slice_no_fold_writes_is_refused", t_reading_a_slice_no_fold_writes_is_refused},
    {"a_reactor_turning_a_fact_into_a_fact_is_refused", t_a_reactor_turning_a_fact_into_a_fact_is_refused},
    {"a_reactor_turning_a_fact_into_a_signal_is_accepted", t_a_reactor_turning_a_fact_into_a_signal_is_accepted},
    {"a_rank_cycle_is_a_wiring_error_with_the_rxwire_report",
     t_a_rank_cycle_is_a_wiring_error_with_the_rxwire_report},
    {"a_fact_nobody_folds_is_a_wiring_error", t_a_fact_nobody_folds_is_a_wiring_error},
    {"a_fold_of_an_undeclared_type_names_the_fold_owner", t_a_fold_of_an_undeclared_type_names_the_fold_owner},
    {"a_reactor_over_the_emit_bound_is_a_wiring_error", t_a_reactor_over_the_emit_bound_is_a_wiring_error},
    {"fanout_of_exactly_32_opens", t_fanout_of_exactly_32_opens},
    {"fanout_of_33_is_refused_and_names_the_input_type", t_fanout_of_33_is_refused_and_names_the_input_type},
    {"a_tick_fanout_of_33_names_club_tick_and_no_module", t_a_tick_fanout_of_33_names_club_tick_and_no_module},
    {"fanout_counts_the_whole_cascade_of_an_input", t_fanout_counts_the_whole_cascade_of_an_input},
    {"exactly_hub_memory_bytes_opens_and_one_byte_less_is_refused",
     t_exactly_hub_memory_bytes_opens_and_one_byte_less_is_refused},
    {"a_type_twice_is_reported_before_a_slice_twice", t_a_type_twice_is_reported_before_a_slice_twice})
