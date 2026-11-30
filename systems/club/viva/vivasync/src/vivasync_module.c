#include "systems/club/viva/vivasync/vivasync.h"

static const uint16_t viva_fold_in[] = {VIVA_STARTED, VIVA_ENDED, VIVA_SYNC_REQUESTED};

static const uint16_t viva_tick_in[] = {CLUB_TICK, CLUB_SYNC_NOW};

static const uint16_t viva_tick_emits[] = {VIVA_STARTED, VIVA_ENDED, VIVA_SYNC_REQUESTED, CLUB_NET_WANTED};

static const uint16_t viva_done_in[] = {CLUB_NET_DONE};

static const uint16_t viva_done_emits[] = {VIVA_ENDED, CLUB_BASE_NOTIFY + CLUB_SIGNALS_AT};

static const uint8_t viva_tick_reads[] = {VIVA_SLICE, CARDPAY_SLICE, WALLET_SLICE, CLUB_SLICE_CALENDAR};

static const uint8_t viva_done_reads[] = {VIVA_SLICE, CLUB_SLICE_NOTIFY};

static const club_fold_t viva_folds[] = {
    {
        .slice = VIVA_SLICE,
        .bytes = sizeof(viva_slice_t),
        .fn = viva_fold,
        .in = viva_fold_in,
        .n_in = (uint8_t)(sizeof(viva_fold_in) / sizeof(viva_fold_in[0])),
        .name = "viva.sync_fold",
    },
};

static const club_reactor_t viva_reactors[] = {
    {
        .fn = viva_react_tick,
        .in = viva_tick_in,
        .n_in = (uint8_t)(sizeof(viva_tick_in) / sizeof(viva_tick_in[0])),
        .reads = viva_tick_reads,
        .n_reads = (uint8_t)(sizeof(viva_tick_reads) / sizeof(viva_tick_reads[0])),
        .emits = viva_tick_emits,
        .n_emits = (uint8_t)(sizeof(viva_tick_emits) / sizeof(viva_tick_emits[0])),
        .max_emit = VIVA_TICK_MAX_EMIT,
        .rank = CLUB_RANK_SYNC,
        .name = "viva.sync_tick",
    },
    {
        .fn = viva_react_done,
        .in = viva_done_in,
        .n_in = (uint8_t)(sizeof(viva_done_in) / sizeof(viva_done_in[0])),
        .reads = viva_done_reads,
        .n_reads = (uint8_t)(sizeof(viva_done_reads) / sizeof(viva_done_reads[0])),
        .emits = viva_done_emits,
        .n_emits = (uint8_t)(sizeof(viva_done_emits) / sizeof(viva_done_emits[0])),
        .max_emit = VIVA_DONE_MAX_EMIT,
        .rank = CLUB_RANK_DOMAIN,
        .name = "viva.sync_done",
    },
};

const club_module_t vivasync_module = {
    .name = "vivasync",
    .types = viva_types,
    .n_types = 3,
    .folds = viva_folds,
    .n_folds = (uint8_t)(sizeof(viva_folds) / sizeof(viva_folds[0])),
    .reactors = viva_reactors,
    .n_reactors = (uint8_t)(sizeof(viva_reactors) / sizeof(viva_reactors[0])),
};

const club_adapter_t viva_adapter = {
    .name = "viva",
    .id = CLUB_ADAPTER_VIVA,
    .sync_slice = VIVA_SLICE,
    .session_bytes = sizeof(viva_session_t),
    .build = viva_build,
    .parse = viva_parse,
    .status = viva_status,
};
