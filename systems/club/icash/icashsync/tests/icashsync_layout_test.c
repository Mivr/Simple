#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/icash/icashsync/tests/synchub.h"

static void t_slice_sizes_and_offsets_are_pinned(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(icash_slice_t), 4368);
    CHECK_EQ_U64(t, sizeof(icash_fetched_t), 8);
    CHECK_EQ_U64(t, offsetof(icash_slice_t, arg), 0);
    CHECK_EQ_U64(t, offsetof(icash_slice_t, call), 56);
    CHECK_EQ_U64(t, offsetof(icash_slice_t, op), 60);
    CHECK_EQ_U64(t, offsetof(icash_slice_t, last_outcome), 62);
    CHECK_EQ_U64(t, offsetof(icash_slice_t, fail_streak), 63);
    CHECK_EQ_U64(t, offsetof(icash_slice_t, started_utc), 64);
    CHECK_EQ_U64(t, offsetof(icash_slice_t, detail_pause_utc), 184);
    CHECK_EQ_U64(t, offsetof(icash_slice_t, pull_offset), 192);
    CHECK_EQ_U64(t, offsetof(icash_slice_t, n_rejected), 236);
    CHECK_EQ_U64(t, offsetof(icash_slice_t, queue_head), 240);
    CHECK_EQ_U64(t, offsetof(icash_slice_t, limited_streak), 246);
    CHECK_EQ_U64(t, offsetof(icash_slice_t, head_attempts), 262);
    CHECK_EQ_U64(t, offsetof(icash_slice_t, reserved), 263);
    CHECK_EQ_U64(t, offsetof(icash_slice_t, queue), 272);
    CHECK_EQ_U64(t, offsetof(icash_slice_t, fetched), 2320);
    CHECK_EQ_U64(t, offsetof(icash_fetched_t, status), 4);
}

static void t_constants_match_the_contract(ctest_t *t) {
    CHECK_EQ_U64(t, ICASH_QUEUE_CAP, 512);
    CHECK_EQ_U64(t, ICASH_FETCHED_CAP, 256);
    CHECK_EQ_U64(t, ICASH_MAX_EMIT, 3);
    CHECK_EQ_U64(t, ICASH_CATALOG_S, 600);
    CHECK_EQ_U64(t, ICASH_RECEIPTS_RUNNING_S, 120);
    CHECK_EQ_U64(t, ICASH_RECEIPTS_IDLE_S, 900);
    CHECK_EQ_U64(t, ICASH_RETRY_CAP_S, 900);
    CHECK_EQ_U64(t, ICASH_DETAIL_BUDGET, 900);
    CHECK_EQ_U64(t, ICASH_SLICE, CLUB_SLICE_ICASH);
}

static bool listed_in(const uint16_t *list, uint8_t n, uint16_t type) {
    uint8_t index;
    for (index = 0; index < n; index++) {
        if (list[index] == type) return true;
    }
    return false;
}

static void t_the_types_are_one_command_and_six_signals(ctest_t *t) {
    size_t index;
    CHECK(t, ev_table_check(icash_types, icash_n_types));
    CHECK_EQ_U64(t, icash_n_types, 7);
    CHECK_EQ_U64(t, icashsync_module.n_types, icash_n_types);
    CHECK(t, icashsync_module.types == icash_types);
    for (index = 0; index < icash_n_types; index++) CHECK_EQ_U64(t, icash_types[index].cls, EV_EPHEMERAL);
    CHECK_EQ_U64(t, ICASH_LISTED, 0x0800);
    CHECK_EQ_U64(t, ICASH_STARTED, 0x0880);
    CHECK_EQ_U64(t, ICASH_REJECTED, 0x0885);
}

static void t_the_fold_owns_the_sync_slice_and_takes_the_six_signals(ctest_t *t) {
    const club_fold_t *fold = &icashsync_module.folds[0];
    uint16_t type;
    CHECK_EQ_STR(t, icashsync_module.name, "icashsync");
    CHECK_EQ_U64(t, icashsync_module.n_folds, 1);
    CHECK_EQ_U64(t, fold->slice, ICASH_SLICE);
    CHECK_EQ_U64(t, fold->bytes, sizeof(icash_slice_t));
    CHECK_EQ_U64(t, fold->n_in, 6);
    for (type = ICASH_STARTED; type <= ICASH_REJECTED; type++) CHECK(t, listed_in(fold->in, fold->n_in, type));
}

static void t_the_reactor_is_a_sync_reactor_of_three_events(ctest_t *t) {
    const club_reactor_t *reactor = &icashsync_module.reactors[0];
    CHECK_EQ_U64(t, icashsync_module.n_reactors, 1);
    CHECK_EQ_U64(t, reactor->rank, CLUB_RANK_SYNC);
    CHECK_EQ_U64(t, reactor->max_emit, 3);
    CHECK_EQ_U64(t, reactor->n_in, 4);
    CHECK(t, listed_in(reactor->in, reactor->n_in, CLUB_TICK));
    CHECK(t, listed_in(reactor->in, reactor->n_in, CLUB_SYNC_NOW));
    CHECK(t, listed_in(reactor->in, reactor->n_in, CLUB_NET_DONE));
    CHECK(t, listed_in(reactor->in, reactor->n_in, ICASH_LISTED));
    CHECK_EQ_U64(t, reactor->n_reads, 4);
    CHECK_EQ_U64(t, reactor->reads[0], ICASH_SLICE);
    CHECK_EQ_U64(t, reactor->reads[1], CLUB_SLICE_POS);
    CHECK_EQ_U64(t, reactor->reads[2], SALES_SLICE);
    CHECK_EQ_U64(t, reactor->reads[3], CLUB_SLICE_CALENDAR);
    CHECK_EQ_U64(t, reactor->n_emits, 7);
    CHECK(t, listed_in(reactor->emits, reactor->n_emits, CLUB_NET_WANTED));
}

static bool consumed_by_a_reactor(const club_module_t *module, uint16_t type) {
    uint8_t index;
    for (index = 0; index < module->n_reactors; index++) {
        if (listed_in(module->reactors[index].in, module->reactors[index].n_in, type)) return true;
    }
    return false;
}

static void t_a_tick_fans_out_to_three_as_nothing_consumes_the_emits(ctest_t *t) {
    const club_module_t *const modules[] = {&cal_module, &catalog_module, &sales_module, &icashsync_module};
    const club_reactor_t *reactor = &icashsync_module.reactors[0];
    size_t module;
    uint8_t emit;
    for (module = 0; module < 4; module++) {
        for (emit = 0; emit < reactor->n_emits; emit++) CHECK(t, !consumed_by_a_reactor(modules[module], reactor->emits[emit]));
        CHECK(t, module == 3 || !consumed_by_a_reactor(modules[module], CLUB_TICK));
    }
}

static void t_the_wiring_opens_in_the_hub_with_its_neighbours(ctest_t *t) {
    CHECK(t, shub_open());
    CHECK(t, shub_sync() != NULL);
    CHECK_EQ_U64(t, ((const unsigned char *)shub_sync())[0], 0);
}

static void t_the_adapter_names_the_pos_and_its_functions(ctest_t *t) {
    CHECK_EQ_STR(t, icash_adapter.name, "pos");
    CHECK_EQ_U64(t, icash_adapter.id, CLUB_ADAPTER_ICASH);
    CHECK_EQ_U64(t, icash_adapter.sync_slice, ICASH_SLICE);
    CHECK_EQ_U64(t, icash_adapter.session_bytes, 304);
    CHECK(t, icash_adapter.build == icash_build);
    CHECK(t, icash_adapter.parse == icash_parse);
    CHECK(t, icash_adapter.status == icash_status);
}

CTEST_SUITE("icashsync_layout",
            {"slice_sizes_and_offsets_are_pinned", t_slice_sizes_and_offsets_are_pinned},
            {"constants_match_the_contract", t_constants_match_the_contract},
            {"the_types_are_one_command_and_six_signals", t_the_types_are_one_command_and_six_signals},
            {"the_fold_owns_the_sync_slice_and_takes_the_six_signals",
             t_the_fold_owns_the_sync_slice_and_takes_the_six_signals},
            {"the_reactor_is_a_sync_reactor_of_three_events", t_the_reactor_is_a_sync_reactor_of_three_events},
            {"a_tick_fans_out_to_three_as_nothing_consumes_the_emits",
             t_a_tick_fans_out_to_three_as_nothing_consumes_the_emits},
            {"the_wiring_opens_in_the_hub_with_its_neighbours", t_the_wiring_opens_in_the_hub_with_its_neighbours},
            {"the_adapter_names_the_pos_and_its_functions", t_the_adapter_names_the_pos_and_its_functions})
