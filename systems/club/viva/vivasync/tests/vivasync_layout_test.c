#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/viva/vivasync/tests/vshub.h"

enum { TICK_REACTOR = 0, DONE_REACTOR = 1, NOON = 1796032800, DAY = 86400 };

static const club_module_t *const hub_modules[] = {&cal_module, &cardpay_module, &wallet_module, &alerts_module,
                                                   &vivasync_module};

static void t_slice_size_and_offsets_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(viva_slice_t), 216);
    CHECK_EQ_U64(test, offsetof(viva_slice_t, arg), 0);
    CHECK_EQ_U64(test, offsetof(viva_slice_t, call), 56);
    CHECK_EQ_U64(test, offsetof(viva_slice_t, op), 60);
    CHECK_EQ_U64(test, offsetof(viva_slice_t, last_outcome), 62);
    CHECK_EQ_U64(test, offsetof(viva_slice_t, fail_streak), 63);
    CHECK_EQ_U64(test, offsetof(viva_slice_t, started_utc), 64);
    CHECK_EQ_U64(test, offsetof(viva_slice_t, account_from_utc), 176);
    CHECK_EQ_U64(test, offsetof(viva_slice_t, window_s), 184);
    CHECK_EQ_U64(test, offsetof(viva_slice_t, reserved), 196);
    CHECK_EQ_U64(test, offsetof(viva_slice_t, not_configured), 200);
    CHECK_EQ_U64(test, offsetof(viva_slice_t, limited_streak), 208);
    CHECK_EQ_U64(test, offsetof(viva_slice_t, reserved2), 209);
}

static void t_constants_match_the_contract(ctest_t *test) {
    CHECK_EQ_U64(test, VIVA_SLICE, 48);
    CHECK_EQ_U64(test, VIVA_TICK_MAX_EMIT, 2);
    CHECK_EQ_U64(test, VIVA_DONE_MAX_EMIT, 2);
    CHECK_EQ_U64(test, VIVA_SPACING_S, 2);
    CHECK_EQ_U64(test, VIVA_RUNNING_S, 300);
    CHECK_EQ_U64(test, VIVA_IDLE_S, 1800);
    CHECK_EQ_U64(test, VIVA_SETTLE_S, 21600);
    CHECK_EQ_U64(test, VIVA_PASS_NIGHTS_MAX, 3);
    CHECK_EQ_U64(test, VIVA_WINDOW_MAX_S, 86400);
    CHECK_EQ_U64(test, VIVA_WINDOW_MIN_S, 1800);
    CHECK_EQ_U64(test, VIVA_WALLETS_S, 900);
    CHECK_EQ_U64(test, VIVA_BENEFICIARIES_S, 21600);
    CHECK_EQ_U64(test, VIVA_ACCOUNT_S, 1800);
    CHECK_EQ_U64(test, VIVA_ACCOUNT_OFF_S, 21600);
    CHECK_EQ_U64(test, VIVA_ACCOUNT_PAGES_MAX, 20);
    CHECK_EQ_U64(test, VIVA_GIVE_UP_S, 60);
    CHECK_EQ_U64(test, VIVA_CONFIG_RETRY_S, 900);
    CHECK_EQ_U64(test, VIVA_FAILING_S, 86400);
    CHECK_EQ_U64(test, VIVA_RETRY_CAP_S, 900);
}

static bool listed_in(const uint16_t *list, uint8_t count, uint16_t type) {
    uint8_t index;
    for (index = 0; index < count; index++) {
        if (list[index] == type) return true;
    }
    return false;
}

static void t_the_types_are_the_three_viva_signals(ctest_t *test) {
    CHECK(test, vivasync_module.types == viva_types);
    CHECK_EQ_U64(test, vivasync_module.n_types, 3);
    CHECK_EQ_U64(test, viva_n_types, 3);
    CHECK_EQ_STR(test, vivasync_module.name, "vivasync");
    CHECK_EQ_U64(test, VIVA_STARTED, 0x0D80);
    CHECK_EQ_U64(test, VIVA_ENDED, 0x0D81);
    CHECK_EQ_U64(test, VIVA_SYNC_REQUESTED, 0x0D82);
}

static void t_the_fold_owns_the_slice_and_takes_the_three_signals(ctest_t *test) {
    const club_fold_t *fold = &vivasync_module.folds[0];
    CHECK_EQ_U64(test, vivasync_module.n_folds, 1);
    CHECK_EQ_U64(test, fold->slice, VIVA_SLICE);
    CHECK_EQ_U64(test, fold->bytes, sizeof(viva_slice_t));
    CHECK(test, fold->fn == viva_fold);
    CHECK_EQ_U64(test, fold->n_in, 3);
    CHECK(test, listed_in(fold->in, fold->n_in, VIVA_STARTED));
    CHECK(test, listed_in(fold->in, fold->n_in, VIVA_ENDED));
    CHECK(test, listed_in(fold->in, fold->n_in, VIVA_SYNC_REQUESTED));
}

static void t_the_tick_reactor_reads_four_slices_and_emits_two(ctest_t *test) {
    const club_reactor_t *reactor = &vivasync_module.reactors[TICK_REACTOR];
    CHECK_EQ_U64(test, vivasync_module.n_reactors, 2);
    CHECK_EQ_STR(test, reactor->name, "viva.sync_tick");
    CHECK(test, reactor->fn == viva_react_tick);
    CHECK_EQ_U64(test, reactor->rank, CLUB_RANK_SYNC);
    CHECK_EQ_U64(test, reactor->max_emit, 2);
    CHECK_EQ_U64(test, reactor->n_in, 2);
    CHECK(test, listed_in(reactor->in, reactor->n_in, CLUB_TICK));
    CHECK(test, listed_in(reactor->in, reactor->n_in, CLUB_SYNC_NOW));
    CHECK_EQ_U64(test, reactor->n_reads, 4);
    CHECK_EQ_U64(test, reactor->reads[0], VIVA_SLICE);
    CHECK_EQ_U64(test, reactor->reads[1], CARDPAY_SLICE);
    CHECK_EQ_U64(test, reactor->reads[2], WALLET_SLICE);
    CHECK_EQ_U64(test, reactor->reads[3], CLUB_SLICE_CALENDAR);
    CHECK_EQ_U64(test, reactor->n_emits, 4);
    CHECK(test, listed_in(reactor->emits, reactor->n_emits, CLUB_NET_WANTED));
    CHECK(test, !listed_in(reactor->emits, reactor->n_emits, NOTIFY_RAISE));
}

static void t_the_done_reactor_reads_notify_and_may_raise(ctest_t *test) {
    const club_reactor_t *reactor = &vivasync_module.reactors[DONE_REACTOR];
    CHECK_EQ_STR(test, reactor->name, "viva.sync_done");
    CHECK(test, reactor->fn == viva_react_done);
    CHECK_EQ_U64(test, reactor->rank, CLUB_RANK_SYNC);
    CHECK_EQ_U64(test, reactor->max_emit, 2);
    CHECK_EQ_U64(test, reactor->n_in, 1);
    CHECK_EQ_U64(test, reactor->in[0], CLUB_NET_DONE);
    CHECK_EQ_U64(test, reactor->n_reads, 2);
    CHECK_EQ_U64(test, reactor->reads[0], VIVA_SLICE);
    CHECK_EQ_U64(test, reactor->reads[1], CLUB_SLICE_NOTIFY);
    CHECK_EQ_U64(test, reactor->n_emits, 2);
    CHECK(test, listed_in(reactor->emits, reactor->n_emits, VIVA_ENDED));
    CHECK(test, listed_in(reactor->emits, reactor->n_emits, NOTIFY_RAISE));
    CHECK(test, NOTIFY_RANK > reactor->rank);
}

static size_t reacting_emit_weight(uint16_t type) {
    size_t module, reactor, weight = 0;
    for (module = 0; module < sizeof hub_modules / sizeof hub_modules[0]; module++) {
        for (reactor = 0; reactor < hub_modules[module]->n_reactors; reactor++) {
            const club_reactor_t *row = &hub_modules[module]->reactors[reactor];
            if (listed_in(row->in, row->n_in, type)) weight += row->max_emit;
        }
    }
    return weight;
}

static size_t emits_consumed(const club_reactor_t *reactor) {
    size_t emit, weight = 0;
    for (emit = 0; emit < reactor->n_emits; emit++) weight += reacting_emit_weight(reactor->emits[emit]);
    return weight;
}

static void t_the_tick_fans_out_two_and_the_done_four(ctest_t *test) {
    const club_reactor_t *tick = &vivasync_module.reactors[TICK_REACTOR];
    const club_reactor_t *done = &vivasync_module.reactors[DONE_REACTOR];
    CHECK_EQ_U64(test, emits_consumed(tick), 0);
    CHECK_EQ_U64(test, tick->max_emit * (1u + emits_consumed(tick)), 2);
    CHECK_EQ_U64(test, reacting_emit_weight(NOTIFY_RAISE), 1);
    CHECK_EQ_U64(test, reacting_emit_weight(NOTIFY_OPENED), 0);
    CHECK_EQ_U64(test, done->max_emit * (1u + reacting_emit_weight(NOTIFY_RAISE)), 4);
    CHECK_EQ_U64(test, reacting_emit_weight(VIVA_STARTED) + reacting_emit_weight(VIVA_ENDED), 0);
    CHECK_EQ_U64(test, reacting_emit_weight(VIVA_SYNC_REQUESTED), 0);
}

static void t_the_wiring_opens_in_the_hub_with_a_zero_slice(ctest_t *test) {
    viva_slice_t zero;
    memset(&zero, 0, sizeof zero);
    CHECK(test, vshub_open());
    CHECK(test, vshub_sync() != NULL);
    CHECK_EQ_MEM(test, vshub_sync(), sizeof zero, &zero, sizeof zero);
}

static void t_measured_fan_out_stays_within_two_and_four(ctest_t *test) {
    CHECK(test, vshub_open());
    vshub_fail(CLUB_NET_UNREACHABLE, 0, 0, VSHUB_FOREVER);
    (void)vshub_ticks(NOON, NOON + DAY + 3600, 60);
    CHECK_EQ_U64(test, vshub_stats.opened, 1);
    CHECK_EQ_U64(test, vshub_stats.max_tick_events, 2);
    CHECK(test, vshub_stats.max_done_events >= 2 && vshub_stats.max_done_events <= 4);
    CHECK_EQ_U64(test, vshub_stats.failed_runs, 0);
    CHECK_EQ_U64(test, vshub_stats.lost_signals, 0);
}

static void t_the_adapter_names_viva_and_its_functions(ctest_t *test) {
    CHECK_EQ_STR(test, viva_adapter.name, "viva");
    CHECK_EQ_U64(test, viva_adapter.id, CLUB_ADAPTER_VIVA);
    CHECK_EQ_U64(test, viva_adapter.sync_slice, VIVA_SLICE);
    CHECK_EQ_U64(test, viva_adapter.session_bytes, 4192);
    CHECK(test, viva_adapter.build == viva_build);
    CHECK(test, viva_adapter.parse == viva_parse);
    CHECK(test, viva_adapter.status == viva_status);
}

CTEST_SUITE("vivasync_layout",
            {"slice_size_and_offsets_are_pinned", t_slice_size_and_offsets_are_pinned},
            {"constants_match_the_contract", t_constants_match_the_contract},
            {"the_types_are_the_three_viva_signals", t_the_types_are_the_three_viva_signals},
            {"the_fold_owns_the_slice_and_takes_the_three_signals",
             t_the_fold_owns_the_slice_and_takes_the_three_signals},
            {"the_tick_reactor_reads_four_slices_and_emits_two", t_the_tick_reactor_reads_four_slices_and_emits_two},
            {"the_done_reactor_reads_notify_and_may_raise", t_the_done_reactor_reads_notify_and_may_raise},
            {"the_tick_fans_out_two_and_the_done_four", t_the_tick_fans_out_two_and_the_done_four},
            {"the_wiring_opens_in_the_hub_with_a_zero_slice", t_the_wiring_opens_in_the_hub_with_a_zero_slice},
            {"measured_fan_out_stays_within_two_and_four", t_measured_fan_out_stays_within_two_and_four},
            {"the_adapter_names_viva_and_its_functions", t_the_adapter_names_viva_and_its_functions})
