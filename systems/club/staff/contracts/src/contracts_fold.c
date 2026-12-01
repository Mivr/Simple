#include <string.h>

#include "systems/club/staff/contracts/src/contracts_internal.h"

void contracts_count_rejected(contracts_slice_t *slice) {
    if (slice->n_rejected < UINT32_MAX) slice->n_rejected++;
}

static bool contract_fact_ok(const contracts_slice_t *slice, const contracts_contract_t *contract) {
    if (contracts_contract_problem(contract) != CONTRACTS_VALID) return false;
    if (contracts_contract_date_problem(contract) != CONTRACTS_VALID || contract->person == 0) return false;
    return contract->contract >= 1 && contract->contract <= contracts_used(slice) + 1u &&
           contract->contract <= CONTRACTS_CAP;
}

static void fold_contract(contracts_slice_t *slice, const ev_t *event) {
    contracts_contract_t contract;
    if (!ev_get(event, contracts_row_type(CONTRACTS_CONTRACT_SET), &contract, sizeof contract) ||
        !contract_fact_ok(slice, &contract)) {
        contracts_count_rejected(slice);
        return;
    }
    slice->contracts[contract.contract - 1u] = contract;
    if (contract.contract > contracts_used(slice)) slice->n_contracts = contract.contract;
}

static void fold_role(contracts_slice_t *slice, const ev_t *event) {
    contracts_role_t role;
    if (!ev_get(event, contracts_row_type(CONTRACTS_ROLE_SET), &role, sizeof role) || role.position == 0 ||
        role.position > CONTRACTS_ROLES_CAP || role.role > CONTRACTS_ROLE_DOOR) {
        contracts_count_rejected(slice);
        return;
    }
    memset(&slice->roles[role.position - 1u], 0, sizeof slice->roles[0]);
    slice->roles[role.position - 1u].position = role.position;
    slice->roles[role.position - 1u].role = role.role;
}

void contracts_fold(void *slice, const ev_t *event) {
    if (slice == NULL || event == NULL) return;
    switch (event->h.type) {
    case CONTRACTS_CONTRACT_SET: fold_contract(slice, event); break;
    case CONTRACTS_ROLE_SET: fold_role(slice, event); break;
    case CONTRACTS_PLANNED_SET: contracts_fold_planned(slice, event); break;
    case CONTRACTS_APPROVED: contracts_fold_approved(slice, event); break;
    case CONTRACTS_REJECTED: contracts_count_rejected(slice); break;
    default: break;
    }
}
