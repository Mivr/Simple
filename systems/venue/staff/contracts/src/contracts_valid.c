#include <stdbool.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/contracts/src/contracts_glue.h"

bool contracts_bytes_zero(const void *bytes, size_t count) {
    const uint8_t *place = bytes;
    for (size_t index = 0; index < count; index++) {
        if (place[index] != 0) return false;
    }
    return true;
}

void contracts_count_up(uint32_t *counter) {
    if (*counter < UINT32_MAX) (*counter)++;
}

bool contracts_call_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    if (call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

int64_t contracts_seconds_of(int64_t time_us) {
    if (time_us == INT64_MIN) return INT64_MIN;
    return time_us / CONTRACTS_MICROSECONDS;
}

static bool daily_minutes_ok(const staff_contract *contract) {
    switch (contract->kind) {
    case STAFF_KIND_PART_TIME:
        return contract->daily_minutes >= CONTRACTS_PART_TIME_MINUTES_MIN &&
               contract->daily_minutes <= CONTRACTS_PART_TIME_MINUTES_MAX;
    case STAFF_KIND_FULL_TIME: return contract->daily_minutes == CONTRACTS_FULL_TIME_MINUTES;
    default: return contract->daily_minutes == 0;
    }
}

static bool reference_ok(const staff_contract *contract) {
    if (contract->reference_months > CONTRACTS_REFERENCE_MONTHS_MAX) return false;
    if (contract->reference_months == 0) return contract->period_start_day == 0;
    if (!contracts_employed_kind(contract->kind)) return false;
    return contracts_month_ok(contract->period_start_day);
}

uint8_t contracts_contract_problem(const staff_contract *contract) {
    if (contract->kind < STAFF_KIND_PART_TIME || contract->kind > STAFF_KIND_CIVIL) {
        return STAFF_CONTRACT_REASON_BAD_FIELD;
    }
    if (!daily_minutes_ok(contract) || !reference_ok(contract)) return STAFF_CONTRACT_REASON_BAD_FIELD;
    if (contract->break_minutes > STAFF_BREAK_MAX) return STAFF_CONTRACT_REASON_BAD_FIELD;
    if ((contract->flags & ~CONTRACTS_NIGHT_WORKER) != 0) return STAFF_CONTRACT_REASON_BAD_FIELD;
    if (!contracts_bytes_zero(contract->reserved, sizeof contract->reserved)) return STAFF_CONTRACT_REASON_BAD_FIELD;
    return CONTRACTS_VALID;
}

static bool optional_day_ok(int32_t day) {
    return day == 0 || contracts_day_ok(day);
}

uint8_t contracts_contract_date_problem(const staff_contract *contract) {
    if (!contracts_day_ok(contract->start_day) || !optional_day_ok(contract->end_day)) {
        return STAFF_CONTRACT_REASON_BAD_DATE;
    }
    if (contract->end_day != 0 && contract->end_day < contract->start_day) return STAFF_CONTRACT_REASON_BAD_DATE;
    if (!optional_day_ok(contract->register_day) || !optional_day_ok(contract->medical_day)) {
        return STAFF_CONTRACT_REASON_BAD_DATE;
    }
    return CONTRACTS_VALID;
}

bool contracts_overlaps(const contracts_book *book, const staff_contract *contract) {
    uint32_t used = contracts_used(book);
    if (!contracts_declared_kind(contract->kind)) return false;
    for (uint32_t index = 0; index < used; index++) {
        const staff_contract *record = &book->contract[index];
        if (index + 1u == contract->contract || record->person != contract->person) continue;
        if (!contracts_declared_kind(record->kind)) continue;
        if (record->start_day > contracts_last_day(contract)) continue;
        if (contract->start_day > contracts_last_day(record)) continue;
        return true;
    }
    return false;
}

bool contracts_row_ok(const staff_schedule_row *row) {
    int64_t longest = (int64_t)CONTRACTS_SHIFT_MAX_MINUTES * CONTRACTS_MINUTE_S;
    if (row->end_utc <= row->start_utc || row->start_utc < 0) return false;
    if (row->end_utc - row->start_utc > longest) return false;
    return row->position != 0 && row->reserved == 0 && row->reserved_tail == 0;
}

bool contracts_rows_ok(const staff_schedule_row *rows, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (!contracts_row_ok(&rows[index])) return false;
    }
    return true;
}

bool contracts_late(int32_t month_day, int64_t seconds) {
    return eutime_local_day(seconds, CONTRACTS_UTC_OFFSET_S) >= month_day;
}

int64_t contracts_gap_s(int64_t later, int64_t earlier) {
    if (earlier < 0 && later > INT64_MAX + earlier) return INT64_MAX;
    if (earlier > 0 && later < INT64_MIN + earlier) return INT64_MIN;
    return later - earlier;
}
