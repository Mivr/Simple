#include "systems/club/bank/wallet/src/wallet_internal.h"

const ev_type_t wallet_types[] = {
    {WALLET_PUT_BALANCE, WALLET_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(wallet_balance_t), "wallet.put_balance"},
    {WALLET_PUT_BENEFICIARY, WALLET_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(wallet_beneficiary_t),
     "wallet.put_beneficiary"},
    {WALLET_PUT_BENEFICIARY_NAME, WALLET_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(wallet_name_t),
     "wallet.put_beneficiary_name"},
    {WALLET_PUT_TXN, WALLET_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(wallet_txn_t), "wallet.put_txn"},
    {WALLET_BALANCE_SET, WALLET_TYPE_VERSION, EV_DURABLE, 0, sizeof(wallet_balance_t), "wallet.balance_set"},
    {WALLET_BENEFICIARY_SET, WALLET_TYPE_VERSION, EV_DURABLE, 0, sizeof(wallet_beneficiary_t),
     "wallet.beneficiary_set"},
    {WALLET_BENEFICIARY_NAMED, WALLET_TYPE_VERSION, EV_DURABLE, 0, sizeof(wallet_name_t), "wallet.beneficiary_named"},
    {WALLET_TXN_SET, WALLET_TYPE_VERSION, EV_DURABLE, 0, sizeof(wallet_txn_t), "wallet.txn_set"},
    {WALLET_REJECTED, WALLET_TYPE_VERSION, EV_DURABLE, 0, sizeof(wallet_rejected_t), "wallet.rejected"},
};

const size_t wallet_n_types = sizeof(wallet_types) / sizeof(wallet_types[0]);

_Static_assert(sizeof(wallet_types) / sizeof(wallet_types[0]) == 9, "four commands and five facts");

const ev_type_t *wallet_row(uint16_t type) {
    size_t row;
    for (row = 0; row < wallet_n_types; row++) {
        if (wallet_types[row].id == type) return &wallet_types[row];
    }
    return NULL;
}

static const uint16_t wallet_commands[] = {
    WALLET_PUT_BALANCE,
    WALLET_PUT_BENEFICIARY,
    WALLET_PUT_BENEFICIARY_NAME,
    WALLET_PUT_TXN,
};

static const uint16_t wallet_facts[] = {
    WALLET_BALANCE_SET, WALLET_BENEFICIARY_SET, WALLET_BENEFICIARY_NAMED, WALLET_TXN_SET, WALLET_REJECTED,
};

static const uint8_t wallet_reads[] = {WALLET_SLICE};

static const club_fold_t wallet_folds[] = {
    {
        .slice = WALLET_SLICE,
        .bytes = sizeof(wallet_slice_t),
        .fn = wallet_fold,
        .in = wallet_facts,
        .n_in = sizeof wallet_facts / sizeof wallet_facts[0],
        .name = "wallet",
    },
};

static const club_reactor_t wallet_reactors[] = {
    {
        .fn = wallet_react,
        .in = wallet_commands,
        .n_in = sizeof wallet_commands / sizeof wallet_commands[0],
        .reads = wallet_reads,
        .n_reads = sizeof wallet_reads / sizeof wallet_reads[0],
        .emits = wallet_facts,
        .n_emits = sizeof wallet_facts / sizeof wallet_facts[0],
        .max_emit = WALLET_MAX_EMIT,
        .rank = CLUB_RANK_DOMAIN,
        .name = "wallet",
    },
};

const club_module_t wallet_module = {
    .name = "wallet",
    .types = wallet_types,
    .n_types = sizeof(wallet_types) / sizeof(wallet_types[0]),
    .folds = wallet_folds,
    .n_folds = sizeof wallet_folds / sizeof wallet_folds[0],
    .reactors = wallet_reactors,
    .n_reactors = sizeof wallet_reactors / sizeof wallet_reactors[0],
};
