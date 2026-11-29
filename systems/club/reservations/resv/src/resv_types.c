#include "systems/club/reservations/resv/resv.h"

enum { RESV_TYPE_VERSION = 1 };

const ev_type_t resv_types[] = {
    {RESV_PUT, RESV_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(resv_core_t), "resv.put"},
    {RESV_PUT_CANCELLED, RESV_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(resv_cancelled_t), "resv.put_cancelled"},
    {RESV_PUT_TEXT, RESV_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(textparts_part_t), "resv.put_text"},
    {RESV_DROP, RESV_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(resv_id_t), "resv.drop"},
    {RESV_REQUEST, RESV_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(resv_request_t), "resv.request"},
    {RESV_REQUEST_TEXT, RESV_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(textparts_part_t), "resv.request_text"},
    {RESV_APPLY, RESV_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(resv_outcome_t), "resv.apply"},
    {RESV_FAIL, RESV_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(resv_outcome_t), "resv.fail"},
    {RESV_SET, RESV_TYPE_VERSION, EV_DURABLE, 0, sizeof(resv_core_t), "resv.set"},
    {RESV_CANCELLED_AT, RESV_TYPE_VERSION, EV_DURABLE, 0, sizeof(resv_cancelled_t), "resv.cancelled_at"},
    {RESV_TEXT_SET, RESV_TYPE_VERSION, EV_DURABLE, 0, sizeof(textparts_part_t), "resv.text_set"},
    {RESV_REMOVED, RESV_TYPE_VERSION, EV_DURABLE, 0, sizeof(resv_id_t), "resv.removed"},
    {RESV_CHANGED_OUTSIDE, RESV_TYPE_VERSION, EV_DURABLE, 0, sizeof(resv_outside_t), "resv.changed_outside"},
    {RESV_REQUESTED, RESV_TYPE_VERSION, EV_DURABLE, 0, sizeof(resv_request_t), "resv.requested"},
    {RESV_REQUEST_TEXT_SET, RESV_TYPE_VERSION, EV_DURABLE, 0, sizeof(textparts_part_t), "resv.request_text_set"},
    {RESV_APPLIED, RESV_TYPE_VERSION, EV_DURABLE, 0, sizeof(resv_outcome_t), "resv.applied"},
    {RESV_FAILED, RESV_TYPE_VERSION, EV_DURABLE, 0, sizeof(resv_outcome_t), "resv.failed"},
    {RESV_CHANGE_FORGOTTEN, RESV_TYPE_VERSION, EV_DURABLE, 0, sizeof(resv_change_id_t), "resv.change_forgotten"},
    {RESV_REJECTED, RESV_TYPE_VERSION, EV_DURABLE, 0, sizeof(resv_rejected_t), "resv.rejected"},
};

const size_t resv_n_types = sizeof(resv_types) / sizeof(resv_types[0]);

_Static_assert(sizeof(resv_types) / sizeof(resv_types[0]) == 19, "eight commands and eleven facts");

static const uint16_t core_in[] = {
    RESV_SET,       RESV_CANCELLED_AT, RESV_REMOVED,          RESV_CHANGED_OUTSIDE, RESV_REQUESTED,
    RESV_APPLIED,   RESV_FAILED,       RESV_CHANGE_FORGOTTEN, RESV_REJECTED,
};

static const uint16_t texts_in[] = {
    RESV_SET, RESV_TEXT_SET, RESV_REQUEST_TEXT_SET, RESV_REMOVED, RESV_APPLIED, RESV_CHANGE_FORGOTTEN,
};

static const uint16_t react_in[] = {
    RESV_PUT, RESV_PUT_CANCELLED, RESV_PUT_TEXT, RESV_DROP, RESV_REQUEST, RESV_REQUEST_TEXT, RESV_APPLY, RESV_FAIL,
};

static const uint8_t react_reads[] = {RESV_SLICE_CORE, RESV_SLICE_TEXTS, CLUB_SLICE_CALENDAR};

static const uint16_t react_emits[] = {
    RESV_SET,       RESV_CANCELLED_AT, RESV_TEXT_SET, RESV_REMOVED,          RESV_CHANGED_OUTSIDE, RESV_REQUESTED,
    RESV_REQUEST_TEXT_SET, RESV_APPLIED, RESV_FAILED, RESV_CHANGE_FORGOTTEN, RESV_REJECTED,
};

static const uint16_t tick_in[] = {CLUB_TICK};

static const uint16_t tick_emits[] = {RESV_FAILED};

static const club_fold_t resv_folds[] = {
    {
        .slice = RESV_SLICE_CORE,
        .bytes = sizeof(resv_slice_t),
        .fn = resv_fold,
        .in = core_in,
        .n_in = sizeof core_in / sizeof core_in[0],
        .name = "resv.core",
    },
    {
        .slice = RESV_SLICE_TEXTS,
        .bytes = sizeof(resv_texts_t),
        .fn = resv_texts_fold,
        .in = texts_in,
        .n_in = sizeof texts_in / sizeof texts_in[0],
        .name = "resv.texts",
    },
};

static const club_reactor_t resv_reactors[] = {
    {
        .fn = resv_react,
        .in = react_in,
        .n_in = sizeof react_in / sizeof react_in[0],
        .reads = react_reads,
        .n_reads = sizeof react_reads / sizeof react_reads[0],
        .emits = react_emits,
        .n_emits = sizeof react_emits / sizeof react_emits[0],
        .max_emit = RESV_MAX_EMIT,
        .rank = CLUB_RANK_DOMAIN,
        .name = "resv.react",
    },
    {
        .fn = resv_tick_react,
        .in = tick_in,
        .n_in = sizeof tick_in / sizeof tick_in[0],
        .reads = react_reads,
        .n_reads = 2,
        .emits = tick_emits,
        .n_emits = sizeof tick_emits / sizeof tick_emits[0],
        .max_emit = RESV_TICK_FAILS,
        .rank = CLUB_RANK_DOMAIN,
        .name = "resv.tick",
    },
};

const club_module_t resv_module = {
    .name = "resv",
    .types = resv_types,
    .n_types = sizeof(resv_types) / sizeof(resv_types[0]),
    .folds = resv_folds,
    .n_folds = sizeof resv_folds / sizeof resv_folds[0],
    .reactors = resv_reactors,
    .n_reactors = sizeof resv_reactors / sizeof resv_reactors[0],
};
