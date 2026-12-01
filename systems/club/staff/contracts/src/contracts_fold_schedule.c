#include <string.h>

#include "systems/club/staff/contracts/src/contracts_internal.h"

static void empty_staging(contracts_slice_t *slice, int32_t month_day) {
    memset(slice->staging, 0, sizeof slice->staging);
    slice->n_staged = 0;
    slice->staging_month = month_day;
}

static bool planned_fact_ok(const contracts_planned_t *planned) {
    if (contracts_planned_problem(planned) != CONTRACTS_VALID || !contracts_month_ok(planned->month_day)) return false;
    return (uint32_t)planned->index + planned->count <= CONTRACTS_STAGING_CAP;
}

static bool already_staged(const contracts_slice_t *slice, const contracts_planned_t *planned) {
    if (slice->staging_month != planned->month_day) return false;
    if ((uint32_t)planned->index + planned->count > slice->n_staged) return false;
    return memcmp(&slice->staging[planned->index], planned->rows, planned->count * sizeof planned->rows[0]) == 0;
}

void contracts_fold_planned(contracts_slice_t *slice, const ev_t *event) {
    contracts_planned_t planned;
    if (!ev_get(event, contracts_row_type(CONTRACTS_PLANNED_SET), &planned, sizeof planned) ||
        !planned_fact_ok(&planned)) {
        contracts_count_rejected(slice);
        return;
    }
    if (planned.index == 0) empty_staging(slice, planned.month_day);
    if (slice->staging_month == planned.month_day && planned.index == slice->n_staged) {
        memcpy(&slice->staging[planned.index], planned.rows, planned.count * sizeof planned.rows[0]);
        slice->n_staged += planned.count;
        return;
    }
    if (!already_staged(slice, &planned)) contracts_count_rejected(slice);
}

static void remove_rows(contracts_slice_t *slice, uint32_t offset, uint32_t count) {
    uint32_t used = slice->n_approved_rows;
    contracts_row_t *first = &slice->approved_rows[offset];
    memmove(first, first + count, (size_t)(used - offset - count) * sizeof *first);
    memset(&slice->approved_rows[used - count], 0, (size_t)count * sizeof *first);
    slice->n_approved_rows = used - count;
}

static void insert_rows(contracts_slice_t *slice, uint32_t offset) {
    uint32_t used = slice->n_approved_rows, count = slice->n_staged;
    contracts_row_t *first = &slice->approved_rows[offset];
    memmove(first + count, first, (size_t)(used - offset) * sizeof *first);
    memcpy(first, slice->staging, (size_t)count * sizeof *first);
    slice->n_approved_rows = used + count;
}

static void place_approval(contracts_slice_t *slice, const contracts_approval_t *approval, uint32_t index) {
    uint32_t used = contracts_approvals_used(slice);
    contracts_approval_t *record = &slice->approvals[index];
    if (index < used && record->month_day == approval->month_day) {
        remove_rows(slice, contracts_month_offset(slice, index), record->shifts);
        *record = *approval;
        return;
    }
    memmove(record + 1, record, (size_t)(used - index) * sizeof *record);
    *record = *approval;
    slice->n_approvals = used + 1u;
}

static bool approval_fits(const contracts_slice_t *slice, const contracts_approval_t *approval, uint32_t index) {
    uint32_t used = contracts_approvals_used(slice);
    bool held = index < used && slice->approvals[index].month_day == approval->month_day;
    uint32_t replaced = held ? slice->approvals[index].shifts : 0;
    if (slice->staging_month != approval->month_day || slice->n_staged != approval->shifts) return false;
    if (slice->n_staged == 0 || slice->n_staged > CONTRACTS_STAGING_CAP) return false;
    if (!held && used >= CONTRACTS_APPROVALS_CAP) return false;
    if (replaced > slice->n_approved_rows) return false;
    return slice->n_approved_rows - replaced + slice->n_staged <= CONTRACTS_ROWS_CAP;
}

void contracts_fold_approved(contracts_slice_t *slice, const ev_t *event) {
    contracts_approval_t approval;
    const contracts_approval_t *held;
    uint32_t index;
    if (!ev_get(event, contracts_row_type(CONTRACTS_APPROVED), &approval, sizeof approval) ||
        contracts_approval_problem(&approval) != CONTRACTS_VALID) {
        contracts_count_rejected(slice);
        return;
    }
    held = contracts_approval(slice, approval.month_day);
    if (held != NULL && memcmp(held, &approval, sizeof approval) == 0) return;
    index = contracts_approval_at(slice, approval.month_day);
    if (!approval_fits(slice, &approval, index)) {
        contracts_count_rejected(slice);
        return;
    }
    place_approval(slice, &approval, index);
    insert_rows(slice, contracts_month_offset(slice, index));
    if (slice->approvals_made < UINT32_MAX) slice->approvals_made++;
    empty_staging(slice, 0);
}
