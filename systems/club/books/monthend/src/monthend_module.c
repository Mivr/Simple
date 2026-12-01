#include "systems/club/books/monthend/monthend.h"

const ev_type_t monthend_types[] = {
    {MONTHEND_MARK, MONTHEND_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(monthend_mark_t), "monthend.mark"},
    {MONTHEND_CLOSE, MONTHEND_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(monthend_close_t), "monthend.close"},
    {MONTHEND_REOPEN, MONTHEND_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(monthend_reopen_t), "monthend.reopen"},
    {MONTHEND_PUT_CLASS, MONTHEND_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(monthend_class_t), "monthend.put_class"},
    {MONTHEND_MARKED, MONTHEND_TYPE_VERSION, EV_DURABLE, 0, sizeof(monthend_mark_t), "monthend.marked"},
    {MONTHEND_CLOSED, MONTHEND_TYPE_VERSION, EV_DURABLE, 0, sizeof(monthend_close_t), "monthend.closed"},
    {MONTHEND_REOPENED, MONTHEND_TYPE_VERSION, EV_DURABLE, 0, sizeof(monthend_reopen_t), "monthend.reopened"},
    {MONTHEND_CLASS_SET, MONTHEND_TYPE_VERSION, EV_DURABLE, 0, sizeof(monthend_class_t), "monthend.class_set"},
    {MONTHEND_REJECTED, MONTHEND_TYPE_VERSION, EV_DURABLE, 0, sizeof(monthend_rejected_t), "monthend.rejected"},
};

const size_t monthend_n_types = sizeof(monthend_types) / sizeof(monthend_types[0]);

_Static_assert(sizeof(monthend_types) / sizeof(monthend_types[0]) == 9, "four commands and five facts");

static const uint16_t monthend_commands[] = {MONTHEND_MARK, MONTHEND_CLOSE, MONTHEND_REOPEN, MONTHEND_PUT_CLASS};

static const uint16_t monthend_facts[] = {
    MONTHEND_MARKED, MONTHEND_CLOSED, MONTHEND_REOPENED, MONTHEND_CLASS_SET, MONTHEND_REJECTED,
};

static const uint8_t monthend_reads[] = {MONTHEND_SLICE};

static const club_fold_t monthend_folds[] = {
    {
        .slice = MONTHEND_SLICE,
        .bytes = sizeof(monthend_slice_t),
        .fn = monthend_fold,
        .in = monthend_facts,
        .n_in = sizeof monthend_facts / sizeof monthend_facts[0],
        .name = "monthend",
    },
};

static const club_reactor_t monthend_reactors[] = {
    {
        .fn = monthend_react,
        .in = monthend_commands,
        .n_in = sizeof monthend_commands / sizeof monthend_commands[0],
        .reads = monthend_reads,
        .n_reads = sizeof monthend_reads / sizeof monthend_reads[0],
        .emits = monthend_facts,
        .n_emits = sizeof monthend_facts / sizeof monthend_facts[0],
        .max_emit = MONTHEND_MAX_EMIT,
        .rank = CLUB_RANK_DOMAIN,
        .name = "monthend",
    },
};

const club_module_t monthend_module = {
    .name = "monthend",
    .types = monthend_types,
    .n_types = sizeof(monthend_types) / sizeof(monthend_types[0]),
    .folds = monthend_folds,
    .n_folds = sizeof monthend_folds / sizeof monthend_folds[0],
    .reactors = monthend_reactors,
    .n_reactors = sizeof monthend_reactors / sizeof monthend_reactors[0],
};
