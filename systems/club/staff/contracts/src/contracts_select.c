#include "lib/fmt/eutime/eutime.h"
#include "systems/club/staff/contracts/src/contracts_internal.h"

uint32_t contracts_used(const contracts_slice_t *slice) {
    return slice->n_contracts < CONTRACTS_CAP ? slice->n_contracts : CONTRACTS_CAP;
}

uint32_t contracts_approvals_used(const contracts_slice_t *slice) {
    return slice->n_approvals < CONTRACTS_APPROVALS_CAP ? slice->n_approvals : CONTRACTS_APPROVALS_CAP;
}

bool contracts_day_ok(int32_t day) {
    return day >= CONTRACTS_DAY_MIN && day <= CONTRACTS_DAY_MAX;
}

bool contracts_month_ok(int32_t month_day) {
    return contracts_day_ok(month_day) && eutime_month_first(month_day) == month_day;
}

bool contracts_employed_kind(uint8_t kind) {
    return kind == CONTRACTS_PART_TIME || kind == CONTRACTS_FULL_TIME;
}

bool contracts_declared_kind(uint8_t kind) {
    return contracts_employed_kind(kind) || kind == CONTRACTS_OWNER;
}

int32_t contracts_last_day(const contracts_contract_t *contract) {
    return contract->end_day == 0 ? CONTRACTS_DAY_MAX : contract->end_day;
}

bool contracts_covers(const contracts_contract_t *contract, int32_t day) {
    return contract->start_day <= day && day <= contracts_last_day(contract);
}

bool contracts_summarised_on(const contracts_contract_t *contract, int32_t day) {
    if (contract->reference_months == 0 || contract->reference_months > CONTRACTS_REFERENCE_MONTHS_MAX) return false;
    return contracts_month_ok(contract->period_start_day) && day >= contract->period_start_day;
}

const contracts_contract_t *contracts_get(const contracts_slice_t *slice, uint16_t contract) {
    if (slice == NULL || contract == 0 || contract > contracts_used(slice)) return NULL;
    return &slice->contracts[contract - 1u];
}

size_t contracts_list(const contracts_slice_t *slice, const contracts_contract_t **out, size_t cap) {
    uint32_t used, index;
    if (slice == NULL || out == NULL) return 0;
    used = contracts_used(slice);
    for (index = 0; index < used && index < cap; index++) out[index] = &slice->contracts[index];
    return index;
}

const contracts_contract_t *contracts_of(const contracts_slice_t *slice, uint32_t person, int32_t day) {
    const contracts_contract_t *civil = NULL;
    uint32_t used, index;
    if (slice == NULL || person == 0 || !contracts_day_ok(day)) return NULL;
    used = contracts_used(slice);
    for (index = 0; index < used; index++) {
        const contracts_contract_t *record = &slice->contracts[index];
        if (record->person != person || !contracts_covers(record, day)) continue;
        if (contracts_declared_kind(record->kind)) return record;
        if (record->kind == CONTRACTS_CIVIL && civil == NULL) civil = record;
    }
    return civil;
}

bool contracts_declared(const contracts_slice_t *slice, uint32_t person, int32_t day) {
    const contracts_contract_t *record = contracts_of(slice, person, day);
    return record != NULL && contracts_declared_kind(record->kind);
}

bool contracts_ever_declared(const contracts_slice_t *slice, uint32_t person) {
    uint32_t used = contracts_used(slice), index;
    for (index = 0; index < used; index++) {
        const contracts_contract_t *record = &slice->contracts[index];
        if (record->person == person && contracts_declared_kind(record->kind)) return true;
    }
    return false;
}

uint8_t contracts_role(const contracts_slice_t *slice, uint8_t position) {
    if (slice == NULL || position == 0 || position > CONTRACTS_ROLES_CAP) return CONTRACTS_ROLE_NONE;
    return slice->roles[position - 1u].role;
}

uint32_t contracts_approval_at(const contracts_slice_t *slice, int32_t month_day) {
    uint32_t used = contracts_approvals_used(slice), index;
    for (index = 0; index < used; index++) {
        if (slice->approvals[index].month_day >= month_day) return index;
    }
    return used;
}

const contracts_approval_t *contracts_approval(const contracts_slice_t *slice, int32_t month_day) {
    uint32_t index;
    if (slice == NULL || !contracts_month_ok(month_day)) return NULL;
    index = contracts_approval_at(slice, month_day);
    if (index >= contracts_approvals_used(slice) || slice->approvals[index].month_day != month_day) return NULL;
    return &slice->approvals[index];
}

uint32_t contracts_month_offset(const contracts_slice_t *slice, uint32_t approval) {
    uint32_t offset = 0, index;
    for (index = 0; index < approval; index++) offset += slice->approvals[index].shifts;
    return offset;
}

size_t contracts_approved_rows(const contracts_slice_t *slice, int32_t month_day, size_t skip,
                               const contracts_row_t **out, size_t cap) {
    const contracts_approval_t *approval = contracts_approval(slice, month_day);
    uint32_t offset;
    size_t written = 0;
    if (approval == NULL || out == NULL) return 0;
    offset = contracts_month_offset(slice, (uint32_t)(approval - slice->approvals));
    while (skip + written < approval->shifts && written < cap) {
        size_t row = offset + skip + written;
        if (row >= CONTRACTS_ROWS_CAP || row >= slice->n_approved_rows) break;
        out[written] = &slice->approved_rows[row];
        written++;
    }
    return written;
}
