#include "systems/club/d1/d1sync/d1sync.h"

const ev_type_t d1sync_types[] = {
    {D1_STARTED, 1, EV_EPHEMERAL, 0, sizeof(d1_started_t), "d1.started"},
    {D1_ENDED, 1, EV_EPHEMERAL, 0, sizeof(club_net_done_t), "d1.ended"},
    {D1_COUNTS, 1, EV_EPHEMERAL, 0, sizeof(d1_counts_t), "d1.counts"},
    {D1_WAKE, 1, EV_EPHEMERAL, 0, sizeof(d1_wake_t), "d1.wake"},
};

const size_t d1sync_n_types = sizeof d1sync_types / sizeof d1sync_types[0];

static const uint16_t d1sync_fold_in[] = {D1_STARTED, D1_ENDED, D1_COUNTS, D1_WAKE};

static const uint16_t d1sync_tick_in[] = {CLUB_TICK, CLUB_SYNC_NOW};

static const uint16_t d1sync_done_in[] = {CLUB_NET_DONE};

static const uint16_t d1sync_tick_emits[] = {D1_COUNTS, D1_WAKE, D1_STARTED, CLUB_NET_WANTED};

static const uint16_t d1sync_done_emits[] = {D1_ENDED, D1_STARTED, CLUB_NET_WANTED};

static const uint8_t d1sync_reads[] = {CLUB_SLICE_D1, CLUB_SLICE_CALENDAR, RESV_SLICE_CORE, RESV_SLICE_TEXTS};

static const club_fold_t d1sync_folds[] = {
    {CLUB_SLICE_D1, sizeof(d1sync_slice_t), d1sync_fold, d1sync_fold_in,
     sizeof d1sync_fold_in / sizeof d1sync_fold_in[0], "d1sync"},
};

static const club_reactor_t d1sync_reactors[] = {
    {d1sync_tick_react, d1sync_tick_in, sizeof d1sync_tick_in / sizeof d1sync_tick_in[0], d1sync_reads,
     sizeof d1sync_reads, d1sync_tick_emits, sizeof d1sync_tick_emits / sizeof d1sync_tick_emits[0],
     D1SYNC_TICK_MAX_EMIT, CLUB_RANK_SYNC, "d1sync_tick"},
    {d1sync_done_react, d1sync_done_in, sizeof d1sync_done_in / sizeof d1sync_done_in[0], d1sync_reads,
     sizeof d1sync_reads, d1sync_done_emits, sizeof d1sync_done_emits / sizeof d1sync_done_emits[0],
     D1SYNC_DONE_MAX_EMIT, CLUB_RANK_SYNC, "d1sync_done"},
};

const club_module_t d1sync_module = {
    "d1sync", d1sync_types, 4, d1sync_folds, 1, d1sync_reactors, 2,
};

const club_adapter_t d1_adapter = {
    "website", CLUB_ADAPTER_D1, CLUB_SLICE_D1, sizeof(d1wire_session_t), d1wire_build, d1wire_parse, d1sync_status,
};
