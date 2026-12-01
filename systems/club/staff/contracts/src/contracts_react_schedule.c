#include "systems/club/staff/contracts/src/contracts_internal.h"

static bool people_known(const people_slice_t *people, const contracts_planned_t *planned) {
    uint8_t index;
    for (index = 0; index < planned->count && index < CONTRACTS_PLANNED_ROWS; index++) {
        if (!people_exists(people, planned->rows[index].person)) return false;
    }
    return true;
}

static uint8_t planned_problem(const void *const *slices, const contracts_planned_t *planned) {
    uint8_t problem = contracts_planned_problem(planned);
    if (problem != CONTRACTS_VALID) return problem;
    if (!contracts_month_ok(planned->month_day)) return CONTRACTS_REJECT_BAD_DATE;
    if (!people_known(slices[2], planned)) return CONTRACTS_REJECT_UNKNOWN;
    problem = contracts_staging_problem(slices[0], planned);
    if (problem != CONTRACTS_VALID) return problem;
    if ((uint32_t)planned->index + planned->count > CONTRACTS_STAGING_CAP) return CONTRACTS_REJECT_FULL;
    return CONTRACTS_VALID;
}

void contracts_react_planned(const void *const *slices, const ev_t *command, rx_emit_t *out) {
    contracts_planned_t planned;
    uint8_t problem;
    if (!ev_get(command, contracts_row_type(CONTRACTS_PUT_PLANNED), &planned, sizeof planned)) return;
    problem = planned_problem(slices, &planned);
    if (problem != CONTRACTS_VALID) {
        contracts_refuse(out, command, (uint32_t)planned.month_day, planned.rows[0].person, problem);
        return;
    }
    contracts_emit(out, command, CONTRACTS_PLANNED_SET, &planned, sizeof planned);
}

static bool staged_match(const contracts_slice_t *slice, const contracts_approval_t *approval) {
    if (slice->staging_month != approval->month_day || slice->n_staged == 0) return false;
    if (slice->n_staged != approval->shifts) return false;
    return contracts_staged_hash(slice) == approval->hash;
}

static bool room_for(const contracts_slice_t *slice, const contracts_approval_t *approval) {
    const contracts_approval_t *held = contracts_approval(slice, approval->month_day);
    uint32_t replaced = held == NULL ? 0 : held->shifts;
    if (held == NULL && contracts_approvals_used(slice) >= CONTRACTS_APPROVALS_CAP) return false;
    return slice->n_approved_rows - replaced + slice->n_staged <= CONTRACTS_ROWS_CAP;
}

void contracts_react_approve(const contracts_slice_t *slice, const ev_t *command, rx_emit_t *out) {
    contracts_approval_t approval;
    uint8_t problem;
    if (!ev_get(command, contracts_row_type(CONTRACTS_APPROVE), &approval, sizeof approval)) return;
    problem = contracts_approval_problem(&approval);
    if (problem == CONTRACTS_VALID && !staged_match(slice, &approval)) problem = CONTRACTS_REJECT_STAGING;
    if (problem == CONTRACTS_VALID && !room_for(slice, &approval)) problem = CONTRACTS_REJECT_FULL;
    if (problem != CONTRACTS_VALID) {
        contracts_refuse(out, command, (uint32_t)approval.month_day, approval.person, problem);
        return;
    }
    contracts_emit(out, command, CONTRACTS_APPROVED, &approval, sizeof approval);
}
