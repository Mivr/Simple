#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/base/hub/tests/hubfx.h"

static hub_t g_hub;
static _Alignas(64) unsigned char g_mem[1024];
static hfx_rec_t g_rec;
static const club_module_t *const k_ledger_first[] = {&hfx_ledger_module, &hfx_tally_module};
static const club_module_t *const k_tally_first[] = {&hfx_tally_module, &hfx_ledger_module};

static bool open_filled(const club_module_t *const *modules) {
    memset(g_mem, 0xA5, sizeof g_mem);
    memset(&g_rec, 0, sizeof g_rec);
    return hub_open(&g_hub, modules, 2, g_mem, sizeof g_mem, NULL) == HUB_OK;
}

static bool all_zero(const void *mem, size_t n) {
    const unsigned char *b = mem;
    size_t i;
    for (i = 0; i < n; i++) {
        if (b[i] != 0) return false;
    }
    return true;
}

static bool aligned(const void *mem) {
    return (uintptr_t)mem % HUB_SLICE_ALIGN == 0;
}

static hub_rc_t run(uint16_t type, uint32_t a) {
    ev_t e = hfx_ev(type, a, 0);
    hub_out_t out = hfx_rec_out(&g_rec);
    return hub_run(&g_hub, &e, &out, NULL);
}

static void t_slices_4_and_24_get_their_own_aligned_zeroed_memory(ctest_t *t) {
    const void *ledger, *tally;
    CHECK(t, open_filled(k_ledger_first));
    ledger = hub_slice(&g_hub, HFX_SLICE_LEDGER);
    tally = hub_slice(&g_hub, HFX_SLICE_TALLY);
    CHECK(t, ledger == g_mem);
    CHECK(t, tally == g_mem + HUB_SLICE_ALIGN);
    CHECK(t, aligned(ledger) && aligned(tally));
    CHECK_EQ_U64(t, hub_slice_bytes(&g_hub, HFX_SLICE_LEDGER), sizeof(hfx_ledger_t));
    CHECK_EQ_U64(t, hub_slice_bytes(&g_hub, HFX_SLICE_TALLY), sizeof(hfx_tally_t));
    CHECK(t, all_zero(ledger, sizeof(hfx_ledger_t)));
    CHECK(t, all_zero(tally, sizeof(hfx_tally_t)));
    CHECK_EQ_U64(t, g_mem[hub_memory_bytes(k_ledger_first, 2)], 0xA5);
}

static void t_dense_order_follows_module_order(ctest_t *t) {
    CHECK(t, open_filled(k_tally_first));
    CHECK(t, hub_slice(&g_hub, HFX_SLICE_TALLY) == g_mem);
    CHECK(t, hub_slice(&g_hub, HFX_SLICE_LEDGER) == g_mem + HUB_SLICE_ALIGN);
}

static void t_a_slice_without_fold_a_root_slice_and_64_are_null(ctest_t *t) {
    CHECK(t, open_filled(k_ledger_first));
    CHECK(t, hub_slice(&g_hub, 0) == NULL);
    CHECK(t, hub_slice(&g_hub, HFX_SLICE_CLOCK) == NULL);
    CHECK(t, hub_slice(&g_hub, CLUB_SLICE_ROOT) == NULL);
    CHECK(t, hub_slice(&g_hub, CLUB_SLICE_IDS) == NULL);
    CHECK(t, hub_slice(&g_hub, 255) == NULL);
    CHECK_EQ_U64(t, hub_slice_bytes(&g_hub, CLUB_SLICE_ROOT), 0);
    CHECK_EQ_U64(t, hub_slice_bytes(&g_hub, CLUB_SLICE_IDS), 0);
    CHECK_EQ_U64(t, hub_slice_bytes(&g_hub, 0), 0);
}

static void t_a_hub_that_is_not_ready_has_no_slices(ctest_t *t) {
    static hub_t never;
    CHECK(t, hub_slice(&never, HFX_SLICE_TALLY) == NULL);
    CHECK(t, hub_slice(NULL, HFX_SLICE_TALLY) == NULL);
    CHECK_EQ_U64(t, hub_slice_bytes(&never, HFX_SLICE_TALLY), 0);
    CHECK_EQ_U64(t, hub_slice_bytes(NULL, HFX_SLICE_TALLY), 0);
    CHECK(t, hub_type(NULL, CLUB_TICK) == NULL);
}

static void check_reads_translated(ctest_t *t) {
    const hfx_ledger_t *ledger = hub_slice(&g_hub, HFX_SLICE_LEDGER);
    CHECK_EQ_U64(t, run(HFX_TALLY_ADD, 30), HUB_OK);
    CHECK_EQ_U64(t, run(HFX_LEDGER_NOTE, 7), HUB_OK);
    CHECK_EQ_U64(t, g_rec.types[1], HFX_LEDGER_NOTED);
    CHECK_EQ_U64(t, g_rec.pairs[1].b, 30);
    CHECK_EQ_U64(t, ledger->last_total, 30);
    CHECK_EQ_U64(t, ledger->last_tag, 7);
}

static void t_a_reactor_reading_slice_24_sees_that_slice_in_either_order(ctest_t *t) {
    CHECK(t, open_filled(k_ledger_first));
    check_reads_translated(t);
    CHECK(t, open_filled(k_tally_first));
    check_reads_translated(t);
}

static void t_tools_see_the_same_slices_through_club_slices(ctest_t *t) {
    club_env_t env;
    club_slices_t none = hub_slices(NULL);
    CHECK(t, open_filled(k_ledger_first));
    memset(&env, 0, sizeof env);
    env.slices = hub_slices(&g_hub);
    CHECK(t, club_slice(&env, HFX_SLICE_TALLY) == hub_slice(&g_hub, HFX_SLICE_TALLY));
    CHECK(t, club_slice(&env, HFX_SLICE_LEDGER) == g_mem);
    CHECK(t, club_slice(&env, CLUB_SLICE_ROOT) == NULL);
    CHECK(t, none.slice(none.ctx, HFX_SLICE_TALLY) == NULL);
}

CTEST_SUITE("hub_dense",
    {"slices_4_and_24_get_their_own_aligned_zeroed_memory", t_slices_4_and_24_get_their_own_aligned_zeroed_memory},
    {"dense_order_follows_module_order", t_dense_order_follows_module_order},
    {"a_slice_without_fold_a_root_slice_and_64_are_null", t_a_slice_without_fold_a_root_slice_and_64_are_null},
    {"a_hub_that_is_not_ready_has_no_slices", t_a_hub_that_is_not_ready_has_no_slices},
    {"a_reactor_reading_slice_24_sees_that_slice_in_either_order",
     t_a_reactor_reading_slice_24_sees_that_slice_in_either_order},
    {"tools_see_the_same_slices_through_club_slices", t_tools_see_the_same_slices_through_club_slices})
