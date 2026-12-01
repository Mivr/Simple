#include "lib/fmt/eutime/eutime.h"
#include "systems/club/staff/contracts/src/contracts_internal.h"

bool contracts_all_zero(const void *bytes, size_t count) {
    const uint8_t *byte = bytes;
    size_t index;
    for (index = 0; index < count; index++) {
        if (byte[index] != 0) return false;
    }
    return true;
}

static bool daily_minutes_ok(const contracts_contract_t *contract) {
    switch (contract->kind) {
    case CONTRACTS_PART_TIME:
        return contract->daily_minutes >= CONTRACTS_PART_TIME_MINUTES_MIN &&
               contract->daily_minutes <= CONTRACTS_PART_TIME_MINUTES_MAX;
    case CONTRACTS_FULL_TIME: return contract->daily_minutes == CONTRACTS_FULL_TIME_MINUTES;
    default: return contract->daily_minutes == 0;
    }
}

static bool reference_ok(const contracts_contract_t *contract) {
    if (contract->reference_months > CONTRACTS_REFERENCE_MONTHS_MAX) return false;
    if (contract->reference_months == 0) return contract->period_start_day == 0;
    if (!contracts_employed_kind(contract->kind)) return false;
    return contracts_month_ok(contract->period_start_day);
}

uint8_t contracts_contract_problem(const contracts_contract_t *contract) {
    if (contract->kind < CONTRACTS_PART_TIME || contract->kind > CONTRACTS_CIVIL) return CONTRACTS_REJECT_BAD_FIELD;
    if (!daily_minutes_ok(contract) || !reference_ok(contract)) return CONTRACTS_REJECT_BAD_FIELD;
    if (contract->break_minutes > CONTRACTS_BREAK_MINUTES_MAX) return CONTRACTS_REJECT_BAD_FIELD;
    if ((contract->flags & ~CONTRACTS_NIGHT_WORKER) != 0) return CONTRACTS_REJECT_BAD_FIELD;
    if (!contracts_all_zero(contract->reserved, sizeof contract->reserved)) return CONTRACTS_REJECT_BAD_FIELD;
    return CONTRACTS_VALID;
}

static bool optional_day_ok(int32_t day) {
    return day == 0 || contracts_day_ok(day);
}

uint8_t contracts_contract_date_problem(const contracts_contract_t *contract) {
    if (!contracts_day_ok(contract->start_day) || !optional_day_ok(contract->end_day)) return CONTRACTS_REJECT_BAD_DATE;
    if (contract->end_day != 0 && contract->end_day < contract->start_day) return CONTRACTS_REJECT_BAD_DATE;
    if (!optional_day_ok(contract->register_day) || !optional_day_ok(contract->medical_day)) {
        return CONTRACTS_REJECT_BAD_DATE;
    }
    return CONTRACTS_VALID;
}

bool contracts_overlaps(const contracts_slice_t *slice, const contracts_contract_t *contract, uint16_t *other) {
    uint32_t used = contracts_used(slice), index;
    if (!contracts_declared_kind(contract->kind)) return false;
    for (index = 0; index < used; index++) {
        const contracts_contract_t *record = &slice->contracts[index];
        if (index + 1u == contract->contract || record->person != contract->person) continue;
        if (!contracts_declared_kind(record->kind)) continue;
        if (record->start_day > contracts_last_day(contract)) continue;
        if (contract->start_day > contracts_last_day(record)) continue;
        *other = (uint16_t)(index + 1u);
        return true;
    }
    return false;
}

static bool row_ok(const contracts_row_t *row) {
    if (row->end_utc <= row->start_utc) return false;
    if (row->end_utc - row->start_utc > (int64_t)CONTRACTS_SHIFT_MAX_MINUTES * CONTRACTS_MINUTE_S) return false;
    return row->position != 0 && row->reserved == 0 && row->reserved2 == 0;
}

uint8_t contracts_planned_problem(const contracts_planned_t *planned) {
    uint8_t index;
    if (planned->count < 1 || planned->count > CONTRACTS_PLANNED_ROWS || planned->reserved != 0) {
        return CONTRACTS_REJECT_BAD_FIELD;
    }
    for (index = 0; index < planned->count; index++) {
        if (!row_ok(&planned->rows[index])) return CONTRACTS_REJECT_BAD_FIELD;
    }
    if (planned->count == 1 && !contracts_all_zero(&planned->rows[1], sizeof planned->rows[1])) {
        return CONTRACTS_REJECT_BAD_FIELD;
    }
    return CONTRACTS_VALID;
}

uint8_t contracts_staging_problem(const contracts_slice_t *slice, const contracts_planned_t *planned) {
    if (planned->count == CONTRACTS_PLANNED_ROWS && !contracts_row_before(&planned->rows[0], &planned->rows[1])) {
        return CONTRACTS_REJECT_STAGING;
    }
    if (planned->index == 0) return CONTRACTS_VALID;
    if (slice->staging_month != planned->month_day || planned->index != slice->n_staged) {
        return CONTRACTS_REJECT_STAGING;
    }
    if (slice->n_staged > CONTRACTS_STAGING_CAP) return CONTRACTS_REJECT_STAGING;
    if (!contracts_row_before(&slice->staging[slice->n_staged - 1u], &planned->rows[0])) {
        return CONTRACTS_REJECT_STAGING;
    }
    return CONTRACTS_VALID;
}

bool contracts_late(int32_t month_day, int64_t decided_utc) {
    return eutime_local_day(decided_utc, CLUB_UTC_OFFSET_S) >= month_day;
}

uint8_t contracts_approval_problem(const contracts_approval_t *approval) {
    if (approval->person == 0 || approval->decided_utc <= 0) return CONTRACTS_REJECT_BAD_FIELD;
    if (approval->late != (contracts_late(approval->month_day, approval->decided_utc) ? 1u : 0u)) {
        return CONTRACTS_REJECT_BAD_FIELD;
    }
    if (!contracts_all_zero(approval->reserved, sizeof approval->reserved)) return CONTRACTS_REJECT_BAD_FIELD;
    if (!contracts_month_ok(approval->month_day)) return CONTRACTS_REJECT_BAD_DATE;
    return CONTRACTS_VALID;
}
