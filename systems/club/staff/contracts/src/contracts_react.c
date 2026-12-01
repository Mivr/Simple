#include <string.h>

#include "systems/club/staff/contracts/src/contracts_internal.h"

static void append(rx_emit_t *out, const ev_t *input, ev_t *event) {
    event->h.corr = input->h.corr;
    event->h.mono_ms = input->h.mono_ms;
    if (out->ev != NULL && out->n < out->cap) {
        out->ev[out->n++] = *event;
    } else if (out->n <= out->cap && out->cap < UINT8_MAX) {
        out->n = (uint8_t)(out->cap + 1u);
    }
}

void contracts_emit(rx_emit_t *out, const ev_t *input, uint16_t type, const void *payload, size_t bytes) {
    ev_t fact;
    if (!ev_put(&fact, contracts_row_type(type), payload, bytes)) return;
    append(out, input, &fact);
}

void contracts_refuse(rx_emit_t *out, const ev_t *command, uint32_t subject_id, uint32_t person, uint8_t reason) {
    contracts_rejected_t rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.id = subject_id;
    rejected.command = command->h.type;
    rejected.reason = reason;
    rejected.person = person;
    contracts_emit(out, command, CONTRACTS_REJECTED, &rejected, sizeof rejected);
}

static uint8_t unknown_problem(const void *const *slices, const contracts_contract_t *contract) {
    if (!people_exists(slices[2], contract->person)) return CONTRACTS_REJECT_UNKNOWN;
    if (contract->contract != 0 && contracts_get(slices[0], contract->contract) == NULL) {
        return CONTRACTS_REJECT_UNKNOWN;
    }
    if (contract->position != 0 && shifts_position(slices[1], contract->position) == NULL) {
        return CONTRACTS_REJECT_UNKNOWN;
    }
    return CONTRACTS_VALID;
}

static uint8_t contract_problem(const void *const *slices, const contracts_contract_t *contract) {
    const contracts_contract_t *held;
    uint16_t other = 0;
    uint8_t problem = contracts_contract_problem(contract);
    if (problem == CONTRACTS_VALID) problem = contracts_contract_date_problem(contract);
    if (problem == CONTRACTS_VALID) problem = unknown_problem(slices, contract);
    if (problem != CONTRACTS_VALID) return problem;
    held = contracts_get(slices[0], contract->contract);
    if (held != NULL && held->person != contract->person) return CONTRACTS_REJECT_FIXED;
    if (contracts_overlaps(slices[0], contract, &other)) return CONTRACTS_REJECT_OVERLAP;
    return CONTRACTS_VALID;
}

void contracts_react_contract(const void *const *slices, const ev_t *command, rx_emit_t *out) {
    const contracts_slice_t *slice = slices[0];
    const contracts_contract_t *held;
    contracts_contract_t contract;
    uint8_t problem;
    if (!ev_get(command, contracts_row_type(CONTRACTS_PUT), &contract, sizeof contract)) return;
    problem = contract_problem(slices, &contract);
    if (problem != CONTRACTS_VALID) {
        contracts_refuse(out, command, contract.contract, contract.person, problem);
        return;
    }
    held = contracts_get(slice, contract.contract);
    if (held != NULL && memcmp(held, &contract, sizeof contract) == 0) return;
    if (held == NULL && contracts_used(slice) >= CONTRACTS_CAP) {
        contracts_refuse(out, command, contract.contract, contract.person, CONTRACTS_REJECT_FULL);
        return;
    }
    if (held == NULL) contract.contract = (uint16_t)(contracts_used(slice) + 1u);
    contracts_emit(out, command, CONTRACTS_CONTRACT_SET, &contract, sizeof contract);
}

void contracts_react_role(const void *const *slices, const ev_t *command, rx_emit_t *out) {
    contracts_role_t role;
    uint8_t problem = CONTRACTS_VALID;
    if (!ev_get(command, contracts_row_type(CONTRACTS_PUT_ROLE), &role, sizeof role)) return;
    if (role.role > CONTRACTS_ROLE_DOOR || !contracts_all_zero(role.reserved, sizeof role.reserved)) {
        problem = CONTRACTS_REJECT_BAD_FIELD;
    } else if (shifts_position(slices[1], role.position) == NULL || role.position > CONTRACTS_ROLES_CAP) {
        problem = CONTRACTS_REJECT_UNKNOWN;
    }
    if (problem != CONTRACTS_VALID) {
        contracts_refuse(out, command, role.position, 0, problem);
        return;
    }
    if (contracts_role(slices[0], role.position) == role.role) return;
    contracts_emit(out, command, CONTRACTS_ROLE_SET, &role, sizeof role);
}

void contracts_react(const void *const *slices, const ev_t *event, rx_emit_t *out) {
    if (slices == NULL || event == NULL || out == NULL) return;
    if (slices[0] == NULL || slices[1] == NULL || slices[2] == NULL) return;
    switch (event->h.type) {
    case CONTRACTS_PUT: contracts_react_contract(slices, event, out); break;
    case CONTRACTS_PUT_ROLE: contracts_react_role(slices, event, out); break;
    case CONTRACTS_PUT_PLANNED: contracts_react_planned(slices, event, out); break;
    case CONTRACTS_APPROVE: contracts_react_approve(slices[0], event, out); break;
    default: break;
    }
}
