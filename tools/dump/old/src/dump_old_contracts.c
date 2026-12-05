#include "lib/fmt/eutime/eutime.h"
#include "systems/club/staff/contracts/contracts.h"
#include "tools/dump/old/dump_old.h"

enum { PAGE_ROWS = 16 };

static void print_contract(dump_old_writer *writer, const contracts_contract_t *contract) {
    dump_old_begin(writer, "contracts.contract");
    dump_old_unsigned(writer, "id", contract->contract);
    dump_old_unsigned(writer, "kind", contract->kind);
    dump_old_unsigned(writer, "reference_months", contract->reference_months);
    dump_old_unsigned(writer, "person", contract->person);
    dump_old_signed(writer, "start_day", contract->start_day);
    dump_old_signed(writer, "end_day", contract->end_day);
    dump_old_unsigned(writer, "daily_minutes", contract->daily_minutes);
    dump_old_unsigned(writer, "break_minutes", contract->break_minutes);
    dump_old_unsigned(writer, "flags", contract->flags);
    dump_old_signed(writer, "register_day", contract->register_day);
    dump_old_signed(writer, "medical_day", contract->medical_day);
    dump_old_signed(writer, "period_start_day", contract->period_start_day);
    dump_old_unsigned(writer, "position", contract->position);
    dump_old_end(writer);
}

static void print_contracts(dump_old_writer *writer, const contracts_slice_t *slice) {
    for (uint16_t number = 1; number <= CONTRACTS_CAP; number++) {
        const contracts_contract_t *contract = contracts_get(slice, number);
        if (contract != NULL) print_contract(writer, contract);
    }
}

static void print_roles(dump_old_writer *writer, const contracts_slice_t *slice) {
    for (size_t index = 0; index < CONTRACTS_ROLES_CAP; index++) {
        if (slice->roles[index].position == 0) continue;
        dump_old_begin(writer, "contracts.role");
        dump_old_unsigned(writer, "position", slice->roles[index].position);
        dump_old_unsigned(writer, "role", slice->roles[index].role);
        dump_old_end(writer);
    }
}

static void row_fields(dump_old_writer *writer, uint64_t index, const contracts_row_t *row) {
    dump_old_unsigned(writer, "index", index);
    dump_old_signed(writer, "start", row->start_utc);
    dump_old_signed(writer, "end", row->end_utc);
    dump_old_unsigned(writer, "person", row->person);
    dump_old_unsigned(writer, "position", row->position);
    dump_old_unsigned(writer, "slot", row->slot);
    dump_old_unsigned(writer, "event_first", row->event_first);
}

static void print_month_row(dump_old_writer *writer, int32_t month, uint64_t index, const contracts_row_t *row) {
    dump_old_begin(writer, "contracts.row");
    dump_old_signed(writer, "month", month);
    row_fields(writer, index, row);
    dump_old_end(writer);
}

static void print_month_rows(dump_old_writer *writer, const contracts_slice_t *slice, int32_t month) {
    const contracts_row_t *page[PAGE_ROWS];
    size_t skip = 0;
    size_t count = contracts_approved_rows(slice, month, skip, page, PAGE_ROWS);
    while (count > 0 && dump_old_status(writer) == DUMP_OLD_OK) {
        for (size_t index = 0; index < count; index++) print_month_row(writer, month, skip + index, page[index]);
        skip += count;
        count = contracts_approved_rows(slice, month, skip, page, PAGE_ROWS);
    }
}

static int64_t approved_on(const contracts_approval_t *approval) {
    if (approval->decided_utc <= 0) return 0;
    return eutime_local_day(approval->decided_utc, CLUB_UTC_OFFSET_S);
}

static void print_approval(dump_old_writer *writer, const contracts_approval_t *approval) {
    dump_old_begin(writer, "contracts.approval");
    dump_old_signed(writer, "month", approval->month_day);
    dump_old_unsigned(writer, "person", approval->person);
    dump_old_unsigned(writer, "shifts", approval->shifts);
    dump_old_unsigned(writer, "minutes", approval->minutes);
    dump_old_unsigned(writer, "hash", approval->hash);
    dump_old_unsigned(writer, "late", approval->late);
    dump_old_signed(writer, "approved_on", approved_on(approval));
    dump_old_end(writer);
}

static void print_approvals(dump_old_writer *writer, const contracts_slice_t *slice) {
    size_t count = slice->n_approvals < CONTRACTS_APPROVALS_CAP ? slice->n_approvals : CONTRACTS_APPROVALS_CAP;
    for (size_t index = 0; index < count && dump_old_status(writer) == DUMP_OLD_OK; index++) {
        print_approval(writer, &slice->approvals[index]);
        print_month_rows(writer, slice, slice->approvals[index].month_day);
    }
}

static void print_staged(dump_old_writer *writer, const contracts_slice_t *slice) {
    size_t count = slice->n_staged < CONTRACTS_STAGING_CAP ? slice->n_staged : CONTRACTS_STAGING_CAP;
    for (size_t index = 0; index < count && dump_old_status(writer) == DUMP_OLD_OK; index++) {
        dump_old_begin(writer, "contracts.staged");
        row_fields(writer, index, &slice->staging[index]);
        dump_old_end(writer);
    }
}

void dump_old_contracts(dump_old_writer *writer) {
    const contracts_slice_t *slice = dump_old_slice(writer, CONTRACTS_SLICE, sizeof(contracts_slice_t));
    if (slice == NULL) return;
    print_contracts(writer, slice);
    print_roles(writer, slice);
    print_approvals(writer, slice);
    print_staged(writer, slice);
    dump_old_begin(writer, "contracts.counts");
    dump_old_unsigned(writer, "contracts", slice->n_contracts);
    dump_old_unsigned(writer, "approvals", slice->n_approvals);
    dump_old_unsigned(writer, "rows", slice->n_approved_rows);
    dump_old_unsigned(writer, "rejected", slice->n_rejected);
    dump_old_unsigned(writer, "approvals_made", slice->approvals_made);
    dump_old_unsigned(writer, "staged", slice->n_staged);
    dump_old_signed(writer, "staging_month", slice->staging_month);
    dump_old_end(writer);
}
