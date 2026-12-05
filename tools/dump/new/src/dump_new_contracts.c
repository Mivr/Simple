#include "systems/venue/staff/contracts/contracts.h"
#include "tools/dump/new/dump_new.h"

enum { PAGE_ROWS = 16 };

static void print_contract(dump_new_writer *writer, const staff_contract *contract) {
    dump_new_begin(writer, "contracts.contract");
    dump_new_unsigned(writer, "id", contract->contract);
    dump_new_unsigned(writer, "kind", contract->kind);
    dump_new_unsigned(writer, "reference_months", contract->reference_months);
    dump_new_unsigned(writer, "person", contract->person);
    dump_new_signed(writer, "start_day", contract->start_day);
    dump_new_signed(writer, "end_day", contract->end_day);
    dump_new_unsigned(writer, "daily_minutes", contract->daily_minutes);
    dump_new_unsigned(writer, "break_minutes", contract->break_minutes);
    dump_new_unsigned(writer, "flags", contract->flags);
    dump_new_signed(writer, "register_day", contract->register_day);
    dump_new_signed(writer, "medical_day", contract->medical_day);
    dump_new_signed(writer, "period_start_day", contract->period_start_day);
    dump_new_unsigned(writer, "position", contract->position);
    dump_new_end(writer);
}

static void print_contracts(dump_new_writer *writer, const contracts_book *book) {
    for (uint16_t number = 1; number <= CONTRACTS_CAP; number++) {
        const staff_contract *contract = contracts_get(book, number);
        if (contract != NULL) print_contract(writer, contract);
    }
}

static void print_roles(dump_new_writer *writer, const contracts_book *book) {
    for (size_t index = 0; index < CONTRACTS_ROLES_CAP; index++) {
        if (book->role[index].position == 0) continue;
        dump_new_begin(writer, "contracts.role");
        dump_new_unsigned(writer, "position", book->role[index].position);
        dump_new_unsigned(writer, "role", book->role[index].role);
        dump_new_end(writer);
    }
}

static void row_fields(dump_new_writer *writer, uint64_t index, const staff_schedule_row *row) {
    dump_new_unsigned(writer, "index", index);
    dump_new_signed(writer, "start", row->start_utc);
    dump_new_signed(writer, "end", row->end_utc);
    dump_new_unsigned(writer, "person", row->person);
    dump_new_unsigned(writer, "position", row->position);
    dump_new_unsigned(writer, "slot", row->slot);
    dump_new_unsigned(writer, "event_first", row->event_first);
}

static void print_month_row(dump_new_writer *writer, int32_t month, uint64_t index, const staff_schedule_row *row) {
    dump_new_begin(writer, "contracts.row");
    dump_new_signed(writer, "month", month);
    row_fields(writer, index, row);
    dump_new_end(writer);
}

static void print_month_rows(dump_new_writer *writer, const contracts_book *book, int32_t month) {
    const staff_schedule_row *rows[PAGE_ROWS];
    contracts_rows_page page = {rows, 0, PAGE_ROWS};
    size_t count = contracts_approved_rows(book, month, &page);
    while (count > 0 && dump_new_status(writer) == DUMP_NEW_OK) {
        for (size_t index = 0; index < count; index++) print_month_row(writer, month, page.skip + index, rows[index]);
        page.skip += count;
        count = contracts_approved_rows(book, month, &page);
    }
}

static void print_approval(dump_new_writer *writer, const contracts_book *book, size_t index) {
    const staff_approval *approval = &book->approval[index];
    dump_new_begin(writer, "contracts.approval");
    dump_new_signed(writer, "month", approval->month_day);
    dump_new_unsigned(writer, "person", approval->person);
    dump_new_unsigned(writer, "shifts", approval->shifts);
    dump_new_unsigned(writer, "minutes", approval->minutes);
    dump_new_unsigned(writer, "hash", approval->hash);
    dump_new_unsigned(writer, "late", approval->late);
    dump_new_signed(writer, "approved_on", book->approved_on[index]);
    dump_new_end(writer);
}

static void print_approvals(dump_new_writer *writer, const contracts_book *book) {
    size_t count = book->n_approvals < CONTRACTS_APPROVALS_CAP ? book->n_approvals : CONTRACTS_APPROVALS_CAP;
    for (size_t index = 0; index < count && dump_new_status(writer) == DUMP_NEW_OK; index++) {
        print_approval(writer, book, index);
        print_month_rows(writer, book, book->approval[index].month_day);
    }
}

static void print_staged(dump_new_writer *writer, const contracts_book *book) {
    size_t count = book->n_staged < CONTRACTS_STAGING_CAP ? book->n_staged : CONTRACTS_STAGING_CAP;
    for (size_t index = 0; index < count && dump_new_status(writer) == DUMP_NEW_OK; index++) {
        dump_new_begin(writer, "contracts.staged");
        row_fields(writer, index, &book->staging[index]);
        dump_new_end(writer);
    }
}

void dump_new_contracts(dump_new_writer *writer) {
    const contracts_book *book = dump_new_state_of(writer, "staff.contracts", sizeof(contracts_book));
    if (book == NULL) return;
    print_contracts(writer, book);
    print_roles(writer, book);
    print_approvals(writer, book);
    print_staged(writer, book);
    dump_new_begin(writer, "contracts.counts");
    dump_new_unsigned(writer, "contracts", book->n_contracts);
    dump_new_unsigned(writer, "approvals", book->n_approvals);
    dump_new_unsigned(writer, "rows", book->n_rows);
    dump_new_unsigned(writer, "rejected", book->n_rejected);
    dump_new_unsigned(writer, "approvals_made", book->n_approvals_made);
    dump_new_unsigned(writer, "staged", book->n_staged);
    dump_new_signed(writer, "staging_month", book->staging_month);
    dump_new_end(writer);
}
