#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/d1/d1sync/tests/d1fx.h"

static void t_payloads_have_their_pinned_sizes(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(d1_counts_t), 8);
    CHECK_EQ_U64(t, sizeof(d1_cursor_t), 24);
    CHECK_EQ_U64(t, offsetof(d1_cursor_t, id), 8);
    CHECK_EQ_U64(t, sizeof(d1_started_t), 72);
    CHECK_EQ_U64(t, offsetof(d1_started_t, op), 4);
    CHECK_EQ_U64(t, offsetof(d1_started_t, now_utc), 8);
    CHECK_EQ_U64(t, offsetof(d1_started_t, arg), 16);
    CHECK_EQ_U64(t, sizeof(d1_wake_t), 8);
    CHECK_EQ_U64(t, sizeof(club_net_done_t), 72);
}

static void t_the_slice_has_its_pinned_layout(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(d1sync_stream_t), 80);
    CHECK_EQ_U64(t, offsetof(d1sync_stream_t, next), 16);
    CHECK_EQ_U64(t, offsetof(d1sync_stream_t, pages), 72);
    CHECK_EQ_U64(t, offsetof(d1sync_stream_t, going), 78);
    CHECK_EQ_U64(t, sizeof(d1sync_push_t), 16);
    CHECK_EQ_U64(t, offsetof(d1sync_push_t, next_utc), 8);
    CHECK_EQ_U64(t, sizeof(d1sync_run_t), 480);
    CHECK_EQ_U64(t, offsetof(d1sync_run_t, call), 48);
    CHECK_EQ_U64(t, offsetof(d1sync_run_t, push), 64);
    CHECK_EQ_U64(t, offsetof(d1sync_run_t, stream), 80);
    CHECK_EQ_U64(t, sizeof(d1sync_slice_t), 512);
    CHECK_EQ_U64(t, offsetof(d1sync_slice_t, counts), 24);
    CHECK_EQ_U64(t, offsetof(d1sync_slice_t, run), 32);
    CHECK_EQ_U64(t, D1SYNC_SLICE, CLUB_SLICE_D1);
}

static void t_the_four_types_are_signals(ctest_t *t) {
    static const char *const names[] = {"d1.started", "d1.ended", "d1.counts", "d1.wake"};
    static const uint16_t sizes[] = {72, 72, 8, 8};
    size_t index;
    CHECK(t, ev_table_check(d1sync_types, d1sync_n_types));
    CHECK_EQ_U64(t, d1sync_n_types, 4);
    for (index = 0; index < d1sync_n_types; index++) {
        CHECK_EQ_U64(t, d1sync_types[index].id, CLUB_BASE_D1 + CLUB_SIGNALS_AT + index);
        CHECK_EQ_U64(t, d1sync_types[index].ver, 1);
        CHECK_EQ_U64(t, d1sync_types[index].cls, EV_EPHEMERAL);
        CHECK_EQ_U64(t, d1sync_types[index].rank, 0);
        CHECK_EQ_U64(t, d1sync_types[index].payload, sizes[index]);
        CHECK_EQ_STR(t, d1sync_types[index].name, names[index]);
    }
}

static void t_the_module_has_one_fold_and_two_reactors(ctest_t *t) {
    const club_reactor_t *reactor = d1sync_module.reactors;
    CHECK_EQ_STR(t, d1sync_module.name, "d1sync");
    CHECK(t, d1sync_module.types == d1sync_types);
    CHECK_EQ_U64(t, d1sync_module.n_folds, 1);
    CHECK_EQ_U64(t, d1sync_module.folds[0].slice, CLUB_SLICE_D1);
    CHECK_EQ_U64(t, d1sync_module.folds[0].bytes, 512);
    CHECK_EQ_U64(t, d1sync_module.folds[0].n_in, 4);
    CHECK_EQ_U64(t, d1sync_module.n_reactors, 2);
    CHECK_EQ_U64(t, reactor[0].max_emit, 3);
    CHECK_EQ_U64(t, reactor[1].max_emit, 3);
    CHECK_EQ_U64(t, reactor[0].rank, CLUB_RANK_SYNC);
    CHECK_EQ_U64(t, reactor[1].rank, CLUB_RANK_SYNC);
    CHECK_EQ_U64(t, reactor[0].n_in, 2);
    CHECK_EQ_U64(t, reactor[0].in[0], CLUB_TICK);
    CHECK_EQ_U64(t, reactor[0].in[1], CLUB_SYNC_NOW);
    CHECK_EQ_U64(t, reactor[1].n_in, 1);
    CHECK_EQ_U64(t, reactor[1].in[0], CLUB_NET_DONE);
    CHECK_EQ_U64(t, reactor[0].n_reads, 4);
    CHECK_EQ_U64(t, reactor[0].reads[0], CLUB_SLICE_D1);
}

static void t_the_adapter_names_the_website(ctest_t *t) {
    CHECK_EQ_STR(t, d1_adapter.name, "website");
    CHECK_EQ_U64(t, d1_adapter.id, CLUB_ADAPTER_D1);
    CHECK_EQ_U64(t, d1_adapter.sync_slice, CLUB_SLICE_D1);
    CHECK_EQ_U64(t, d1_adapter.session_bytes, 712);
    CHECK(t, d1_adapter.build != NULL && d1_adapter.parse != NULL && d1_adapter.status == d1sync_status);
}

static void t_a_hub_with_calendar_and_reservations_opens(ctest_t *t) {
    CHECK(t, dfx_open());
    CHECK(t, dfx_sync() != NULL);
    CHECK(t, dfx_resv() != NULL);
    CHECK(t, dfx_cal() != NULL);
}

static void t_the_signals_reach_the_hub_output_as_signals(ctest_t *t) {
    club_tick_t tick = {DFX_NOW, 0};
    club_sync_now_t now;
    memset(&now, 0, sizeof now);
    now.adapter = CLUB_ADAPTER_D1;
    CHECK(t, dfx_open());
    CHECK_EQ_U64(t, dfx_command(CLUB_TICK, &tick, sizeof tick), HUB_OK);
    CHECK_EQ_U64(t, dfx_signals(D1_STARTED), 1);
    CHECK_EQ_U64(t, dfx_signals(CLUB_NET_WANTED), 1);
    CHECK_EQ_U64(t, dfx_sync()->run.call, 1);
    CHECK_EQ_U64(t, dfx_command(CLUB_SYNC_NOW, &now, sizeof now), HUB_OK);
    CHECK_EQ_U64(t, dfx_signals(D1_WAKE), 1);
    CHECK_EQ_U64(t, dfx_facts(), 0);
    CHECK(t, dfx_quiet());
}

CTEST_SUITE("d1sync_layout", {"payloads_have_their_pinned_sizes", t_payloads_have_their_pinned_sizes},
            {"the_slice_has_its_pinned_layout", t_the_slice_has_its_pinned_layout},
            {"the_four_types_are_signals", t_the_four_types_are_signals},
            {"the_module_has_one_fold_and_two_reactors", t_the_module_has_one_fold_and_two_reactors},
            {"the_adapter_names_the_website", t_the_adapter_names_the_website},
            {"a_hub_with_calendar_and_reservations_opens", t_a_hub_with_calendar_and_reservations_opens},
            {"the_signals_reach_the_hub_output_as_signals", t_the_signals_reach_the_hub_output_as_signals})
