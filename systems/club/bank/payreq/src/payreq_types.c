#include "systems/club/bank/payreq/payreq.h"

const ev_type_t payreq_types[] = {
    {PAYREQ_REQUEST, PAYREQ_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(payreq_request_t), "payreq.request"},
    {PAYREQ_PUT_REASON, PAYREQ_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(textparts_part_t), "payreq.put_reason"},
    {PAYREQ_MARK_PAID, PAYREQ_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(payreq_paid_t), "payreq.mark_paid"},
    {PAYREQ_CANCEL, PAYREQ_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(payreq_cancel_t), "payreq.cancel"},
    {PAYREQ_ADDED, PAYREQ_TYPE_VERSION, EV_DURABLE, 0, sizeof(payreq_request_t), "payreq.added"},
    {PAYREQ_REASON_SET, PAYREQ_TYPE_VERSION, EV_DURABLE, 0, sizeof(textparts_part_t), "payreq.reason_set"},
    {PAYREQ_PAYMENT_MARKED, PAYREQ_TYPE_VERSION, EV_DURABLE, 0, sizeof(payreq_paid_t), "payreq.payment_marked"},
    {PAYREQ_CANCEL_RECORDED, PAYREQ_TYPE_VERSION, EV_DURABLE, 0, sizeof(payreq_cancel_t), "payreq.cancel_recorded"},
    {PAYREQ_REJECTED, PAYREQ_TYPE_VERSION, EV_DURABLE, 0, sizeof(payreq_rejected_t), "payreq.rejected"},
};

const size_t payreq_n_types = sizeof(payreq_types) / sizeof(payreq_types[0]);

_Static_assert(sizeof(payreq_types) / sizeof(payreq_types[0]) == 9, "four commands and five facts");

static const uint16_t payreq_commands[] = {PAYREQ_REQUEST, PAYREQ_PUT_REASON, PAYREQ_MARK_PAID, PAYREQ_CANCEL};

static const uint16_t payreq_facts[] = {
    PAYREQ_ADDED, PAYREQ_REASON_SET, PAYREQ_PAYMENT_MARKED, PAYREQ_CANCEL_RECORDED, PAYREQ_REJECTED,
};

static const uint16_t payreq_core_in[] = {PAYREQ_ADDED, PAYREQ_PAYMENT_MARKED, PAYREQ_CANCEL_RECORDED, PAYREQ_REJECTED};

static const uint16_t payreq_texts_in[] = {PAYREQ_ADDED, PAYREQ_REASON_SET};

static const uint16_t payreq_watch_in[] = {CLUB_TICK};

static const uint16_t payreq_watch_emits[] = {CLUB_BASE_NOTIFY + CLUB_SIGNALS_AT};

static const uint8_t payreq_reads[] = {PAYREQ_SLICE, PAYREQ_TEXTS_SLICE};

static const uint8_t payreq_watch_reads[] = {PAYREQ_SLICE, CARDPAY_SLICE, SALES_SLICE, CLUB_SLICE_NOTIFY};

static const club_fold_t payreq_folds[] = {
    {
        .slice = PAYREQ_SLICE,
        .bytes = sizeof(payreq_slice_t),
        .fn = payreq_fold,
        .in = payreq_core_in,
        .n_in = sizeof payreq_core_in / sizeof payreq_core_in[0],
        .name = "payreq",
    },
    {
        .slice = PAYREQ_TEXTS_SLICE,
        .bytes = sizeof(payreq_texts_t),
        .fn = payreq_texts_fold,
        .in = payreq_texts_in,
        .n_in = sizeof payreq_texts_in / sizeof payreq_texts_in[0],
        .name = "payreq.texts",
    },
};

static const club_reactor_t payreq_reactors[] = {
    {
        .fn = payreq_react,
        .in = payreq_commands,
        .n_in = sizeof payreq_commands / sizeof payreq_commands[0],
        .reads = payreq_reads,
        .n_reads = sizeof payreq_reads / sizeof payreq_reads[0],
        .emits = payreq_facts,
        .n_emits = sizeof payreq_facts / sizeof payreq_facts[0],
        .max_emit = PAYREQ_MAX_EMIT,
        .rank = CLUB_RANK_DOMAIN,
        .name = "payreq",
    },
    {
        .fn = payreq_watch,
        .in = payreq_watch_in,
        .n_in = sizeof payreq_watch_in / sizeof payreq_watch_in[0],
        .reads = payreq_watch_reads,
        .n_reads = sizeof payreq_watch_reads / sizeof payreq_watch_reads[0],
        .emits = payreq_watch_emits,
        .n_emits = sizeof payreq_watch_emits / sizeof payreq_watch_emits[0],
        .max_emit = PAYREQ_WATCH_MAX_EMIT,
        .rank = CLUB_RANK_DOMAIN,
        .name = "bank.watch",
    },
};

const club_module_t payreq_module = {
    .name = "payreq",
    .types = payreq_types,
    .n_types = sizeof(payreq_types) / sizeof(payreq_types[0]),
    .folds = payreq_folds,
    .n_folds = sizeof payreq_folds / sizeof payreq_folds[0],
    .reactors = payreq_reactors,
    .n_reactors = sizeof payreq_reactors / sizeof payreq_reactors[0],
};
