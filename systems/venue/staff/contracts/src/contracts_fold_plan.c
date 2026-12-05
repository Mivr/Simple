#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/contracts/src/contracts_glue.h"

static void empty_staging(contracts_book *book, int32_t month_day) {
    memset(book->staging, 0, sizeof book->staging);
    book->n_staged = 0;
    book->staging_month = month_day;
}

static bool planned_fact_ok(const staff_planned *planned, ev_bytes tail) {
    if (planned->row_count < 1 || planned->row_count > CONTRACTS_BATCH_ROWS) return false;
    if (tail.len != (uint32_t)planned->row_count * sizeof(staff_schedule_row) || !contracts_month_ok(planned->month_day)) {
        return false;
    }
    return (uint32_t)planned->index + planned->row_count <= CONTRACTS_STAGING_CAP;
}

static bool already_staged(const contracts_book *book, const staff_planned *planned, const staff_schedule_row *rows) {
    if (book->staging_month != planned->month_day) return false;
    if ((uint32_t)planned->index + planned->row_count > book->n_staged) return false;
    return memcmp(&book->staging[planned->index], rows, planned->row_count * sizeof rows[0]) == 0;
}

void contracts_book_on_planned_set(contracts_book *state, const ev_head *head, const staff_planned *event,
                                   ev_bytes tail) {
    staff_schedule_row rows[CONTRACTS_BATCH_ROWS];
    (void)head;
    if (!planned_fact_ok(event, tail)) {
        contracts_count_up(&state->n_rejected);
        return;
    }
    memcpy(rows, tail.bytes, tail.len);
    if (!contracts_rows_ok(rows, event->row_count)) {
        contracts_count_up(&state->n_rejected);
        return;
    }
    if (event->index == 0) empty_staging(state, event->month_day);
    if (state->staging_month == event->month_day && event->index == state->n_staged) {
        memcpy(&state->staging[event->index], rows, tail.len);
        state->n_staged += event->row_count;
        return;
    }
    if (!already_staged(state, event, rows)) contracts_count_up(&state->n_rejected);
}

static void remove_rows(contracts_book *book, uint32_t offset, uint32_t count) {
    uint32_t used = book->n_rows;
    staff_schedule_row *first = &book->row[offset];
    memmove(first, first + count, (size_t)(used - offset - count) * sizeof *first);
    memset(&book->row[used - count], 0, (size_t)count * sizeof *first);
    book->n_rows = used - count;
}

static void insert_rows(contracts_book *book, uint32_t offset) {
    uint32_t used = book->n_rows;
    uint32_t count = book->n_staged;
    staff_schedule_row *first = &book->row[offset];
    memmove(first + count, first, (size_t)(used - offset) * sizeof *first);
    memcpy(first, book->staging, (size_t)count * sizeof *first);
    book->n_rows = used + count;
}

static void place_approval(contracts_book *book, const staff_approval *approval, uint32_t index, int32_t day) {
    uint32_t used = contracts_approvals_used(book);
    staff_approval *record = &book->approval[index];
    if (index < used && record->month_day == approval->month_day) {
        remove_rows(book, contracts_month_offset(book, index), record->shifts);
    } else {
        memmove(record + 1, record, (size_t)(used - index) * sizeof *record);
        memmove(&book->approved_on[index + 1u], &book->approved_on[index], (size_t)(used - index) * sizeof day);
        book->n_approvals = used + 1u;
    }
    *record = *approval;
    book->approved_on[index] = day;
}

static bool rows_fit(const contracts_book *book, uint32_t replaced) {
    if (replaced > book->n_rows || book->n_rows > CONTRACTS_ROWS_CAP) return false;
    return book->n_rows - replaced + book->n_staged <= CONTRACTS_ROWS_CAP;
}

static bool approval_fits(const contracts_book *book, const staff_approval *approval, uint32_t index) {
    uint32_t used = contracts_approvals_used(book);
    bool held = index < used && book->approval[index].month_day == approval->month_day;
    uint32_t replaced = held ? book->approval[index].shifts : 0;
    if (book->staging_month != approval->month_day || book->n_staged != approval->shifts) return false;
    if (book->n_staged == 0 || book->n_staged > CONTRACTS_STAGING_CAP) return false;
    if (!held && used >= CONTRACTS_APPROVALS_CAP) return false;
    return rows_fit(book, replaced);
}

static bool approval_fact_ok(const staff_approval *approval) {
    if (approval->person == 0 || approval->late > 1 || !contracts_month_ok(approval->month_day)) return false;
    return contracts_bytes_zero(approval->reserved, sizeof approval->reserved);
}

void contracts_book_on_approved(contracts_book *state, const ev_head *head, const staff_approval *event) {
    const staff_approval *held;
    uint32_t index;
    int32_t day = head->time_us > 0 ? eutime_local_day(head->time_us / CONTRACTS_MICROSECONDS, CONTRACTS_UTC_OFFSET_S) : 0;
    if (!approval_fact_ok(event)) {
        contracts_count_up(&state->n_rejected);
        return;
    }
    held = contracts_approval_of(state, event->month_day);
    if (held != NULL && memcmp(held, event, sizeof *event) == 0 && contracts_approved_on(state, event->month_day) == day) return;
    index = contracts_approval_at(state, event->month_day);
    if (!approval_fits(state, event, index)) {
        contracts_count_up(&state->n_rejected);
        return;
    }
    place_approval(state, event, index, day);
    insert_rows(state, contracts_month_offset(state, index));
    contracts_count_up(&state->n_approvals_made);
    empty_staging(state, 0);
}
