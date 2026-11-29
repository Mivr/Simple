#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/base/hub/tests/hubfx.h"

static hub_t g_hub;
static _Alignas(64) unsigned char g_mem[1024];
static const club_module_t *const k_three[] = {&hfx_ledger_module, &hfx_tally_module, &hfx_clock_module};
static const club_module_t *const k_with_null[] = {&hfx_ledger_module, NULL};

static bool refused(hub_rc_t rc, uint16_t module, size_t n) {
    hub_report_t r;
    memset(&r, 0x5A, sizeof r);
    return hgen_open(&g_hub, n, &r) == rc && r.rc == rc && r.module == module && r.wiring.err == RXW_OK &&
           r.wiring.type == RXW_NONE && r.wiring.reactor == RXW_NONE &&
           hub_type(&g_hub, CLUB_TICK) == NULL;
}

static void t_no_modules_open_with_only_the_root_types(ctest_t *t) {
    hub_report_t r;
    size_t i;
    CHECK_EQ_U64(t, hub_open(&g_hub, NULL, 0, NULL, 0, &r), HUB_OK);
    CHECK_EQ_U64(t, r.rc, HUB_OK);
    CHECK_EQ_U64(t, r.module, HUB_NO_MODULE);
    CHECK_EQ_U64(t, r.wiring.err, RXW_OK);
    for (i = 0; i < club_root_n_types; i++) {
        const ev_type_t *row = hub_type(&g_hub, club_root_types[i].id);
        CHECK(t, row != NULL && row->id == club_root_types[i].id && row->cls == club_root_types[i].cls);
    }
    CHECK(t, hub_type(&g_hub, HFX_TALLY_ADD) == NULL);
    CHECK(t, hub_type(&g_hub, 0) == NULL);
    CHECK(t, hub_slice(&g_hub, 0) == NULL);
    CHECK_EQ_U64(t, hub_memory_bytes(NULL, 0), 0);
}

static void t_a_tick_into_a_hub_without_modules_changes_nothing(ctest_t *t) {
    static ev_t facts[4];
    static hub_memlog_t log = {facts, 4, 0, NULL, 0, 0, 0};
    hub_out_t out = hub_memlog_out(&log);
    hub_ran_t ran;
    ev_t tick = hfx_tick(600);
    CHECK_EQ_U64(t, hub_open(&g_hub, NULL, 0, NULL, 0, NULL), HUB_OK);
    CHECK_EQ_U64(t, hub_run(&g_hub, &tick, &out, &ran), HUB_OK);
    CHECK_EQ_U64(t, ran.facts + ran.signals + ran.flags, 0);
    CHECK_EQ_U64(t, log.n_facts + log.signals_lost, 0);
}

static void t_open_refuses_a_null_hub(ctest_t *t) {
    hub_report_t r;
    CHECK_EQ_U64(t, hub_open(NULL, k_three, 3, g_mem, sizeof g_mem, &r), HUB_E_ARG);
    CHECK_EQ_U64(t, r.rc, HUB_E_ARG);
    CHECK_EQ_U64(t, r.module, HUB_NO_MODULE);
}

static void t_open_refuses_null_modules_with_a_count(ctest_t *t) {
    hub_report_t r;
    CHECK_EQ_U64(t, hub_open(&g_hub, NULL, 1, g_mem, sizeof g_mem, &r), HUB_E_ARG);
    CHECK_EQ_U64(t, r.module, HUB_NO_MODULE);
}

static void t_open_refuses_a_null_module_pointer_and_names_it(ctest_t *t) {
    hub_report_t r;
    CHECK_EQ_U64(t, hub_open(&g_hub, k_with_null, 2, g_mem, sizeof g_mem, &r), HUB_E_ARG);
    CHECK_EQ_U64(t, r.module, 1);
}

static void t_open_refuses_a_table_that_is_null_with_a_count(ctest_t *t) {
    hgen_reset();
    hgen_module(1)->n_types = 3;
    CHECK(t, refused(HUB_E_ARG, 1, 2));
    hgen_reset();
    hgen_module(0)->n_folds = 1;
    CHECK(t, refused(HUB_E_ARG, 0, 2));
    hgen_reset();
    hgen_module(1)->n_reactors = 2;
    CHECK(t, refused(HUB_E_ARG, 1, 2));
}

static void t_open_refuses_a_fold_without_fn_name_or_in_list(ctest_t *t) {
    club_fold_t *f;
    hgen_reset();
    f = hgen_folds(hgen_module(1), 2, 0);
    f[1].fn = NULL;
    CHECK(t, refused(HUB_E_ARG, 1, 2));
    f[1].fn = f[0].fn;
    f[1].name = NULL;
    CHECK(t, refused(HUB_E_ARG, 1, 2));
    f[1].name = "gen.fold";
    f[1].n_in = 2;
    CHECK(t, refused(HUB_E_ARG, 1, 2));
}

static void t_open_refuses_a_reactor_without_fn_name_or_lists(ctest_t *t) {
    club_reactor_t *r;
    hgen_reset();
    r = hgen_reactors(hgen_module(2), 1);
    r->fn = NULL;
    CHECK(t, refused(HUB_E_ARG, 2, 3));
    hgen_reset();
    hgen_reactors(hgen_module(2), 1)->name = NULL;
    CHECK(t, refused(HUB_E_ARG, 2, 3));
    hgen_reset();
    hgen_reactors(hgen_module(2), 1)->n_in = 1;
    CHECK(t, refused(HUB_E_ARG, 2, 3));
    hgen_reset();
    hgen_reactors(hgen_module(2), 1)->n_reads = 1;
    CHECK(t, refused(HUB_E_ARG, 2, 3));
    hgen_reset();
    hgen_reactors(hgen_module(2), 1)->n_emits = 1;
    CHECK(t, refused(HUB_E_ARG, 2, 3));
}

static void t_open_refuses_null_or_unaligned_memory_when_a_module_has_a_fold(ctest_t *t) {
    hub_report_t r;
    CHECK_EQ_U64(t, hub_open(&g_hub, k_three, 3, NULL, sizeof g_mem, &r), HUB_E_ARG);
    CHECK_EQ_U64(t, r.module, HUB_NO_MODULE);
    CHECK_EQ_U64(t, hub_open(&g_hub, k_three, 3, g_mem + 1, sizeof g_mem - 1, &r), HUB_E_ARG);
    CHECK_EQ_U64(t, hub_open(&g_hub, k_three, 3, g_mem + 32, sizeof g_mem - 32, &r), HUB_E_ARG);
    CHECK_EQ_U64(t, hub_open(&g_hub, k_three, 3, g_mem + 64, sizeof g_mem - 64, &r), HUB_OK);
}

static void t_open_takes_null_memory_when_no_module_has_a_fold(ctest_t *t) {
    hub_report_t r;
    hgen_reset();
    hgen_types(hgen_module(0), 3, HGEN_FIRST_ID, EV_EPHEMERAL);
    hgen_reactors(hgen_module(1), 1);
    CHECK_EQ_U64(t, hub_open(&g_hub, hgen_modules(), 2, NULL, 0, &r), HUB_OK);
    CHECK(t, hub_type(&g_hub, HGEN_FIRST_ID + 2) != NULL);
}

static void t_open_works_without_a_report(ctest_t *t) {
    CHECK_EQ_U64(t, hub_open(&g_hub, k_three, 3, g_mem, sizeof g_mem, NULL), HUB_OK);
    CHECK_EQ_U64(t, hub_open(&g_hub, k_three, 3, NULL, sizeof g_mem, NULL), HUB_E_ARG);
    CHECK_EQ_U64(t, hub_open(NULL, k_three, 3, g_mem, sizeof g_mem, NULL), HUB_E_ARG);
}

static void t_a_module_declaring_a_root_type_id_is_refused(ctest_t *t) {
    hgen_reset();
    hgen_types(hgen_module(1), 1, CLUB_BASE_ROOT + 0x10, EV_EPHEMERAL);
    CHECK(t, refused(HUB_E_ROOT, 1, 2));
    hgen_reset();
    hgen_types(hgen_module(0), 1, CLUB_BASE_ROOT + 0xFF, EV_DURABLE);
    CHECK(t, refused(HUB_E_ROOT, 0, 1));
    hgen_reset();
    hgen_types(hgen_module(0), 1, CLUB_BASE_ROOT + 0x100, EV_DURABLE);
    CHECK_EQ_U64(t, hgen_open(&g_hub, 1, NULL), HUB_OK);
}

static void t_a_fold_or_reactor_consuming_club_called_is_refused(ctest_t *t) {
    club_fold_t *f;
    club_reactor_t *r;
    hgen_reset();
    f = hgen_folds(hgen_module(1), 1, 0);
    f->in = hgen_same_ids(CLUB_CALLED);
    f->n_in = 1;
    CHECK(t, refused(HUB_E_ROOT, 1, 2));
    hgen_reset();
    r = hgen_reactors(hgen_module(0), 1);
    r->in = hgen_same_ids(CLUB_CALLED);
    r->n_in = 1;
    CHECK(t, refused(HUB_E_ROOT, 0, 1));
}

static bool emitting_is_refused(uint16_t id) {
    club_reactor_t *r;
    hgen_reset();
    r = hgen_reactors(hgen_module(0), 1);
    r->emits = hgen_same_ids(id);
    r->n_emits = 1;
    r->max_emit = 1;
    return refused(HUB_E_ROOT, 0, 1);
}

static void t_a_reactor_may_emit_no_root_type_but_net_wanted(ctest_t *t) {
    CHECK(t, emitting_is_refused(CLUB_TICK));
    CHECK(t, emitting_is_refused(CLUB_SYNC_NOW));
    CHECK(t, emitting_is_refused(CLUB_NET_DONE));
    CHECK(t, emitting_is_refused(CLUB_CALLED));
    CHECK(t, !emitting_is_refused(CLUB_NET_WANTED));
    CHECK_EQ_U64(t, hub_open(&g_hub, k_three, 3, g_mem, sizeof g_mem, NULL), HUB_OK);
}

static void t_a_fold_or_read_on_a_root_slice_is_refused(ctest_t *t) {
    club_reactor_t *r;
    hgen_reset();
    hgen_folds(hgen_module(0), 1, CLUB_SLICE_ROOT);
    CHECK(t, refused(HUB_E_ROOT, 0, 1));
    hgen_reset();
    hgen_folds(hgen_module(0), 1, CLUB_SLICE_IDS - 1);
    CHECK(t, refused(HUB_E_ROOT, 0, 1));
    hgen_reset();
    hgen_folds(hgen_module(0), 1, 0);
    r = hgen_reactors(hgen_module(1), 1);
    r->reads = hgen_same_slices(CLUB_SLICE_ROOT + 1);
    r->n_reads = 1;
    CHECK(t, refused(HUB_E_ROOT, 1, 2));
}

static void t_a_slice_id_of_64_or_more_is_refused(ctest_t *t) {
    club_reactor_t *r;
    hgen_reset();
    hgen_folds(hgen_module(0), 1, CLUB_SLICE_IDS);
    CHECK(t, refused(HUB_E_SLICE_ID, 0, 1));
    CHECK_EQ_U64(t, hub_memory_bytes(hgen_modules(), 1), 0);
    hgen_reset();
    hgen_folds(hgen_module(0), 1, 0);
    r = hgen_reactors(hgen_module(1), 1);
    r->reads = hgen_same_slices(200);
    r->n_reads = 1;
    CHECK(t, refused(HUB_E_SLICE_ID, 1, 2));
}

static void t_root_rules_are_checked_before_slice_ids(ctest_t *t) {
    hgen_reset();
    hgen_folds(hgen_module(0), 1, CLUB_SLICE_IDS);
    hgen_types(hgen_module(1), 1, CLUB_TICK, EV_EPHEMERAL);
    CHECK(t, refused(HUB_E_ROOT, 1, 2));
}

static void t_a_failed_open_leaves_the_hub_not_ready(ctest_t *t) {
    static hub_memlog_t log;
    hub_out_t out = hub_memlog_out(&log);
    ev_t add = hfx_ev(HFX_TALLY_ADD, 5, 0);
    CHECK_EQ_U64(t, hub_open(&g_hub, k_three, 3, g_mem, sizeof g_mem, NULL), HUB_OK);
    CHECK_EQ_U64(t, hub_open(&g_hub, k_with_null, 2, g_mem, sizeof g_mem, NULL), HUB_E_ARG);
    CHECK_EQ_U64(t, hub_run(&g_hub, &add, &out, NULL), HUB_E_NOT_READY);
    CHECK(t, hub_slice(&g_hub, HFX_SLICE_TALLY) == NULL);
    CHECK(t, hub_type(&g_hub, CLUB_TICK) == NULL);
}

static void t_opening_a_ready_hub_again_starts_over_with_zeroed_slices(ctest_t *t) {
    static ev_t facts[8];
    static hub_memlog_t log = {facts, 8, 0, NULL, 0, 0, 0};
    hub_out_t out = hub_memlog_out(&log);
    ev_t add = hfx_ev(HFX_TALLY_ADD, 5, 0);
    const hfx_tally_t *tally;
    CHECK_EQ_U64(t, hub_open(&g_hub, k_three, 3, g_mem, sizeof g_mem, NULL), HUB_OK);
    CHECK_EQ_U64(t, hub_run(&g_hub, &add, &out, NULL), HUB_OK);
    tally = hub_slice(&g_hub, HFX_SLICE_TALLY);
    CHECK_EQ_U64(t, tally->total, 5);
    CHECK_EQ_U64(t, hub_open(&g_hub, k_three, 3, g_mem, sizeof g_mem, NULL), HUB_OK);
    tally = hub_slice(&g_hub, HFX_SLICE_TALLY);
    CHECK_EQ_U64(t, tally->total, 0);
    CHECK_EQ_U64(t, tally->n_added, 0);
}

CTEST_SUITE("hub_open",
    {"no_modules_open_with_only_the_root_types", t_no_modules_open_with_only_the_root_types},
    {"a_tick_into_a_hub_without_modules_changes_nothing", t_a_tick_into_a_hub_without_modules_changes_nothing},
    {"open_refuses_a_null_hub", t_open_refuses_a_null_hub},
    {"open_refuses_null_modules_with_a_count", t_open_refuses_null_modules_with_a_count},
    {"open_refuses_a_null_module_pointer_and_names_it", t_open_refuses_a_null_module_pointer_and_names_it},
    {"open_refuses_a_table_that_is_null_with_a_count", t_open_refuses_a_table_that_is_null_with_a_count},
    {"open_refuses_a_fold_without_fn_name_or_in_list", t_open_refuses_a_fold_without_fn_name_or_in_list},
    {"open_refuses_a_reactor_without_fn_name_or_lists", t_open_refuses_a_reactor_without_fn_name_or_lists},
    {"open_refuses_null_or_unaligned_memory_when_a_module_has_a_fold",
     t_open_refuses_null_or_unaligned_memory_when_a_module_has_a_fold},
    {"open_takes_null_memory_when_no_module_has_a_fold", t_open_takes_null_memory_when_no_module_has_a_fold},
    {"open_works_without_a_report", t_open_works_without_a_report},
    {"a_module_declaring_a_root_type_id_is_refused", t_a_module_declaring_a_root_type_id_is_refused},
    {"a_fold_or_reactor_consuming_club_called_is_refused", t_a_fold_or_reactor_consuming_club_called_is_refused},
    {"a_reactor_may_emit_no_root_type_but_net_wanted", t_a_reactor_may_emit_no_root_type_but_net_wanted},
    {"a_fold_or_read_on_a_root_slice_is_refused", t_a_fold_or_read_on_a_root_slice_is_refused},
    {"a_slice_id_of_64_or_more_is_refused", t_a_slice_id_of_64_or_more_is_refused},
    {"root_rules_are_checked_before_slice_ids", t_root_rules_are_checked_before_slice_ids},
    {"a_failed_open_leaves_the_hub_not_ready", t_a_failed_open_leaves_the_hub_not_ready},
    {"opening_a_ready_hub_again_starts_over_with_zeroed_slices",
     t_opening_a_ready_hub_again_starts_over_with_zeroed_slices})
