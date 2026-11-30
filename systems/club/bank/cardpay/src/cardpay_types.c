#include "systems/club/bank/cardpay/cardpay.h"

const ev_type_t cardpay_types[] = {
    {CARDPAY_PUT_SALE, CARDPAY_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(cardpay_sale_t), "cardpay.put_sale"},
    {CARDPAY_PUT_TAKEN_UP_TO, CARDPAY_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(cardpay_taken_up_to_t),
     "cardpay.put_taken_up_to"},
    {CARDPAY_SALE_SET, CARDPAY_TYPE_VERSION, EV_DURABLE, 0, sizeof(cardpay_sale_t), "cardpay.sale_set"},
    {CARDPAY_TAKEN_UP_TO, CARDPAY_TYPE_VERSION, EV_DURABLE, 0, sizeof(cardpay_taken_up_to_t), "cardpay.taken_up_to"},
    {CARDPAY_REJECTED, CARDPAY_TYPE_VERSION, EV_DURABLE, 0, sizeof(cardpay_rejected_t), "cardpay.rejected"},
};

const size_t cardpay_n_types = sizeof(cardpay_types) / sizeof(cardpay_types[0]);

_Static_assert(sizeof(cardpay_types) / sizeof(cardpay_types[0]) == 5, "two commands and three facts");

static const uint16_t cardpay_commands[] = {CARDPAY_PUT_SALE, CARDPAY_PUT_TAKEN_UP_TO};

static const uint16_t cardpay_facts[] = {CARDPAY_SALE_SET, CARDPAY_TAKEN_UP_TO, CARDPAY_REJECTED};

static const uint8_t cardpay_reads[] = {CARDPAY_SLICE};

static const club_fold_t cardpay_folds[] = {
    {
        .slice = CARDPAY_SLICE,
        .bytes = sizeof(cardpay_slice_t),
        .fn = cardpay_fold,
        .in = cardpay_facts,
        .n_in = sizeof cardpay_facts / sizeof cardpay_facts[0],
        .name = "cardpay",
    },
};

static const club_reactor_t cardpay_reactors[] = {
    {
        .fn = cardpay_react,
        .in = cardpay_commands,
        .n_in = sizeof cardpay_commands / sizeof cardpay_commands[0],
        .reads = cardpay_reads,
        .n_reads = sizeof cardpay_reads / sizeof cardpay_reads[0],
        .emits = cardpay_facts,
        .n_emits = sizeof cardpay_facts / sizeof cardpay_facts[0],
        .max_emit = CARDPAY_MAX_EMIT,
        .rank = CLUB_RANK_DOMAIN,
        .name = "cardpay",
    },
};

const club_module_t cardpay_module = {
    .name = "cardpay",
    .types = cardpay_types,
    .n_types = sizeof(cardpay_types) / sizeof(cardpay_types[0]),
    .folds = cardpay_folds,
    .n_folds = sizeof cardpay_folds / sizeof cardpay_folds[0],
    .reactors = cardpay_reactors,
    .n_reactors = sizeof cardpay_reactors / sizeof cardpay_reactors[0],
};
