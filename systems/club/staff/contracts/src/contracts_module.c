#include "systems/club/notify/alerts/alerts.h"
#include "systems/club/staff/contracts/src/contracts_internal.h"

const ev_type_t contracts_types[] = {
    {CONTRACTS_PUT, CONTRACTS_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(contracts_contract_t), "contracts.put"},
    {CONTRACTS_PUT_ROLE, CONTRACTS_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(contracts_role_t), "contracts.put_role"},
    {CONTRACTS_APPROVE, CONTRACTS_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(contracts_approval_t), "contracts.approve"},
    {CONTRACTS_PUT_PLANNED, CONTRACTS_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(contracts_planned_t),
     "contracts.put_planned"},
    {CONTRACTS_CONTRACT_SET, CONTRACTS_TYPE_VERSION, EV_DURABLE, 0, sizeof(contracts_contract_t),
     "contracts.contract_set"},
    {CONTRACTS_ROLE_SET, CONTRACTS_TYPE_VERSION, EV_DURABLE, 0, sizeof(contracts_role_t), "contracts.role_set"},
    {CONTRACTS_APPROVED, CONTRACTS_TYPE_VERSION, EV_DURABLE, 0, sizeof(contracts_approval_t), "contracts.approved"},
    {CONTRACTS_REJECTED, CONTRACTS_TYPE_VERSION, EV_DURABLE, 0, sizeof(contracts_rejected_t), "contracts.rejected"},
    {CONTRACTS_PLANNED_SET, CONTRACTS_TYPE_VERSION, EV_DURABLE, 0, sizeof(contracts_planned_t),
     "contracts.planned_set"},
};

const size_t contracts_n_types = sizeof(contracts_types) / sizeof(contracts_types[0]);

const ev_type_t *contracts_row_type(uint16_t type_id) {
    size_t row;
    for (row = 0; row < contracts_n_types; row++) {
        if (contracts_types[row].id == type_id) return &contracts_types[row];
    }
    return NULL;
}

_Static_assert(sizeof(contracts_types) / sizeof(contracts_types[0]) == 9, "four commands and five facts");

static const uint16_t contracts_commands[] = {
    CONTRACTS_PUT, CONTRACTS_PUT_ROLE, CONTRACTS_APPROVE, CONTRACTS_PUT_PLANNED,
};

static const uint16_t contracts_facts[] = {
    CONTRACTS_CONTRACT_SET, CONTRACTS_ROLE_SET, CONTRACTS_APPROVED, CONTRACTS_REJECTED, CONTRACTS_PLANNED_SET,
};

static const uint8_t contracts_reads[] = {CONTRACTS_SLICE, SHIFTS_SLICE, CLUB_SLICE_PEOPLE};

static const uint16_t contracts_watch_in[] = {CLUB_TICK};

static const uint16_t contracts_watch_emits[] = {NOTIFY_RAISE};

static const uint8_t contracts_watch_reads[] = {
    CONTRACTS_SLICE, SHIFTS_SLICE, CLUB_SLICE_CALENDAR, SALES_SLICE, CLUB_SLICE_PEOPLE, NOTIFY_SLICE,
};

_Static_assert(sizeof contracts_watch_reads == CONTRACTS_WATCH_READ_SLICES, "the watch reads six slices");

static const club_fold_t contracts_folds[] = {
    {
        .slice = CONTRACTS_SLICE,
        .bytes = sizeof(contracts_slice_t),
        .fn = contracts_fold,
        .in = contracts_facts,
        .n_in = sizeof contracts_facts / sizeof contracts_facts[0],
        .name = "contracts",
    },
};

static const club_reactor_t contracts_reactors[] = {
    {
        .fn = contracts_react,
        .in = contracts_commands,
        .n_in = sizeof contracts_commands / sizeof contracts_commands[0],
        .reads = contracts_reads,
        .n_reads = sizeof contracts_reads / sizeof contracts_reads[0],
        .emits = contracts_facts,
        .n_emits = sizeof contracts_facts / sizeof contracts_facts[0],
        .max_emit = CONTRACTS_MAX_EMIT,
        .rank = CLUB_RANK_DOMAIN,
        .name = "contracts",
    },
    {
        .fn = contracts_watch,
        .in = contracts_watch_in,
        .n_in = sizeof contracts_watch_in / sizeof contracts_watch_in[0],
        .reads = contracts_watch_reads,
        .n_reads = sizeof contracts_watch_reads / sizeof contracts_watch_reads[0],
        .emits = contracts_watch_emits,
        .n_emits = sizeof contracts_watch_emits / sizeof contracts_watch_emits[0],
        .max_emit = CONTRACTS_RAISE_PER_TICK,
        .rank = CLUB_RANK_DOMAIN,
        .name = "contracts.watch",
    },
};

const club_module_t contracts_module = {
    .name = "contracts",
    .types = contracts_types,
    .n_types = sizeof(contracts_types) / sizeof(contracts_types[0]),
    .folds = contracts_folds,
    .n_folds = sizeof contracts_folds / sizeof contracts_folds[0],
    .reactors = contracts_reactors,
    .n_reactors = sizeof contracts_reactors / sizeof contracts_reactors[0],
};
