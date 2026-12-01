#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/staff/contracts/tests/cfx.h"

static const uint64_t FNV_OFFSET = 14695981039346656037u;
static const uint64_t FNV_PRIME = 1099511628211u;

enum { RECEIPT_BASE = 5000, MINUTE_S = 60, SPREAD_S = 50 };

static uint32_t g_next_receipt = RECEIPT_BASE;

bool cfx_receipts(int32_t night, uint8_t reg, int hour, unsigned count, int32_t cents_each) {
    sales_receipt_t receipt;
    unsigned index;
    for (index = 0; index < count; index++) {
        memset(&receipt, 0, sizeof receipt);
        receipt.receipt = g_next_receipt++;
        receipt.night = night;
        receipt.complete_utc = eutime_night_start_utc(night, CLUB_UTC_OFFSET_S) + (int64_t)hour * CFX_HOUR +
                               (int64_t)(index % SPREAD_S) * MINUTE_S;
        receipt.cash_cents = cents_each;
        receipt.reg = reg;
        receipt.status = SALES_STATUS_COMPLETE;
        receipt.kind = SALES_KIND_SALE;
        if (cfx_send(SALES_PUT_RECEIPT, &receipt, sizeof receipt) != 1) return false;
        if (cfx_last()->h.type != SALES_RECEIPT_SET) return false;
    }
    return true;
}

bool cfx_final_up_to(int64_t up_to_utc) {
    sales_taken_up_to_t mark = {up_to_utc};
    return cfx_send(SALES_PUT_TAKEN_UP_TO, &mark, sizeof mark) == 1;
}

contracts_contract_t cfx_contract(uint32_t person, uint8_t kind, const char *start_day, uint16_t daily_minutes) {
    contracts_contract_t contract;
    memset(&contract, 0, sizeof contract);
    contract.kind = kind;
    contract.person = person;
    contract.start_day = cfx_day(start_day);
    contract.daily_minutes = daily_minutes;
    if (kind == CONTRACTS_PART_TIME || kind == CONTRACTS_FULL_TIME) {
        contract.register_day = contract.start_day;
        contract.medical_day = contract.start_day;
        contract.break_minutes = CFX_BREAK;
    }
    return contract;
}

contracts_contract_t cfx_summarised(uint32_t person, const char *start_day, const char *period_month) {
    contracts_contract_t contract = cfx_contract(person, CONTRACTS_PART_TIME, start_day, CFX_PART_DAILY);
    contract.reference_months = 1;
    contract.period_start_day = cfx_month(period_month);
    contract.flags = CONTRACTS_NIGHT_WORKER;
    return contract;
}

bool cfx_put(const contracts_contract_t *contract) {
    return cfx_send(CONTRACTS_PUT, contract, sizeof *contract) == 1 &&
           cfx_last()->h.type == CONTRACTS_CONTRACT_SET;
}

bool cfx_role(uint8_t position, uint8_t role) {
    contracts_role_t record;
    memset(&record, 0, sizeof record);
    record.position = position;
    record.role = role;
    return cfx_send(CONTRACTS_PUT_ROLE, &record, sizeof record) == 1 && cfx_last()->h.type == CONTRACTS_ROLE_SET;
}

size_t cfx_findings(const char *from_day, const char *to_day, contracts_finding_t *out) {
    size_t matched = 0;
    size_t written = contracts_findings(cfx_contracts(), cfx_shifts(), cfx_cal(), cfx_people(), cfx_day(from_day),
                                        cfx_day(to_day), out, CFX_FINDINGS_CAP, &matched);
    return written == matched ? written : 0;
}

size_t cfx_count_rule(const contracts_finding_t *found, size_t count, uint8_t rule) {
    size_t index, total = 0;
    for (index = 0; index < count; index++) {
        if (found[index].rule == rule) total++;
    }
    return total;
}

const contracts_finding_t *cfx_rule(const contracts_finding_t *found, size_t count, uint8_t rule) {
    size_t index;
    for (index = 0; index < count; index++) {
        if (found[index].rule == rule) return &found[index];
    }
    return NULL;
}

contracts_row_t cfx_row(int64_t start_utc, int32_t minutes, uint32_t person, uint8_t position, uint8_t slot) {
    contracts_row_t row;
    memset(&row, 0, sizeof row);
    row.start_utc = start_utc;
    row.end_utc = start_utc + (int64_t)minutes * MINUTE_S;
    row.person = person;
    row.position = position;
    row.slot = slot;
    return row;
}

contracts_planned_t cfx_planned(int32_t month_day, uint16_t index, const contracts_row_t *rows, uint8_t count) {
    contracts_planned_t planned;
    uint8_t row;
    memset(&planned, 0, sizeof planned);
    planned.month_day = month_day;
    planned.index = index;
    planned.count = count;
    for (row = 0; row < count && row < CONTRACTS_PLANNED_ROWS; row++) planned.rows[row] = rows[row];
    return planned;
}

contracts_approval_t cfx_approval(int32_t month_day, int64_t decided_utc, uint32_t shifts, uint64_t hash) {
    contracts_approval_t approval;
    memset(&approval, 0, sizeof approval);
    approval.month_day = month_day;
    approval.person = CFX_DECIDER;
    approval.decided_utc = decided_utc;
    approval.shifts = shifts;
    approval.hash = hash;
    approval.late = eutime_local_day(decided_utc, CLUB_UTC_OFFSET_S) >= month_day ? 1 : 0;
    return approval;
}

uint8_t cfx_stage(int32_t month_day, const contracts_row_t *rows, uint16_t count) {
    uint16_t index;
    uint8_t outcome = CFX_NOTHING;
    for (index = 0; index < count; index = (uint16_t)(index + CONTRACTS_PLANNED_ROWS)) {
        uint8_t part = (uint8_t)(count - index < CONTRACTS_PLANNED_ROWS ? count - index : CONTRACTS_PLANNED_ROWS);
        contracts_planned_t planned = cfx_planned(month_day, index, rows + index, part);
        outcome = cfx_outcome(CONTRACTS_PUT_PLANNED, &planned, sizeof planned, CONTRACTS_PLANNED_SET);
        if (outcome != CFX_ACCEPTED) return outcome;
    }
    return outcome;
}

static uint64_t mix(uint64_t hash, uint64_t value, int bytes) {
    int index;
    for (index = 0; index < bytes; index++) hash = (hash ^ (uint8_t)(value >> (8 * index))) * FNV_PRIME;
    return hash;
}

uint64_t cfx_hash(const contracts_row_t *rows, uint16_t count) {
    uint64_t hash = FNV_OFFSET;
    uint16_t index;
    for (index = 0; index < count; index++) {
        hash = mix(hash, (uint64_t)rows[index].start_utc, 8);
        hash = mix(hash, (uint64_t)rows[index].end_utc, 8);
        hash = mix(hash, rows[index].person, 4);
        hash = mix(hash, rows[index].position, 1);
        hash = mix(hash, rows[index].slot, 1);
    }
    return hash;
}

uint8_t cfx_approve_now(int32_t month_day, int64_t decided_utc) {
    const contracts_slice_t *slice = cfx_contracts();
    contracts_approval_t approval =
        cfx_approval(month_day, decided_utc, slice->n_staged, cfx_hash(slice->staging, (uint16_t)slice->n_staged));
    return cfx_outcome(CONTRACTS_APPROVE, &approval, sizeof approval, CONTRACTS_APPROVED);
}
