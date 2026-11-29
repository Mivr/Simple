#include "systems/club/icash/icashsync/icashsync.h"

static const uint16_t icash_fold_in[] = {
    ICASH_STARTED, ICASH_ENDED, ICASH_QUEUED, ICASH_COUNTS, ICASH_SYNC_REQUESTED, ICASH_REJECTED,
};

static const uint16_t icash_react_in[] = {CLUB_TICK, CLUB_SYNC_NOW, CLUB_NET_DONE, ICASH_LISTED};

static const uint16_t icash_react_emits[] = {
    ICASH_STARTED, ICASH_ENDED,    ICASH_QUEUED,   ICASH_COUNTS,
    ICASH_SYNC_REQUESTED, ICASH_REJECTED, CLUB_NET_WANTED,
};

static const uint8_t icash_reads[] = {ICASH_SLICE, CLUB_SLICE_POS, SALES_SLICE, CLUB_SLICE_CALENDAR};

static const club_fold_t icash_folds[] = {
    {
        .slice = ICASH_SLICE,
        .bytes = sizeof(icash_slice_t),
        .fn = icash_fold,
        .in = icash_fold_in,
        .n_in = (uint8_t)(sizeof(icash_fold_in) / sizeof(icash_fold_in[0])),
        .name = "icash.sync_fold",
    },
};

static const club_reactor_t icash_reactors[] = {
    {
        .fn = icash_react,
        .in = icash_react_in,
        .n_in = (uint8_t)(sizeof(icash_react_in) / sizeof(icash_react_in[0])),
        .reads = icash_reads,
        .n_reads = (uint8_t)(sizeof(icash_reads) / sizeof(icash_reads[0])),
        .emits = icash_react_emits,
        .n_emits = (uint8_t)(sizeof(icash_react_emits) / sizeof(icash_react_emits[0])),
        .max_emit = ICASH_MAX_EMIT,
        .rank = CLUB_RANK_SYNC,
        .name = "icash.sync_react",
    },
};

const club_module_t icashsync_module = {
    .name = "icashsync",
    .types = icash_types,
    .n_types = 7,
    .folds = icash_folds,
    .n_folds = (uint8_t)(sizeof(icash_folds) / sizeof(icash_folds[0])),
    .reactors = icash_reactors,
    .n_reactors = (uint8_t)(sizeof(icash_reactors) / sizeof(icash_reactors[0])),
};

const club_adapter_t icash_adapter = {
    .name = "pos",
    .id = CLUB_ADAPTER_ICASH,
    .sync_slice = ICASH_SLICE,
    .session_bytes = sizeof(icash_session_t),
    .build = icash_build,
    .parse = icash_parse,
    .status = icash_status,
};
