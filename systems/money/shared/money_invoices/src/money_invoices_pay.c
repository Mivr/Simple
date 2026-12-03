#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/shared/money_invoices/src/money_invoices_part.h"

static const money_invoices_record *read_record(const money_invoices_slice *slice, uint32_t invoice) {
    return money_invoices_state_of(slice, invoice) == INVOICES_READ ? money_invoices_record_of(slice, invoice) : NULL;
}

static uint8_t request_status(const money_invoices_link *link) {
    return link == NULL ? MONEY_INVOICES_REQUEST_UNKNOWN : link->request_status;
}

static bool entry_live(const money_invoices_link *link) {
    return link != NULL && link->entry_live != 0;
}

bool money_invoices_link_live(const money_invoices_slice *slice, uint32_t invoice, const money_invoices_link *link) {
    const money_invoices_record *record = money_invoices_record_of(slice, invoice);
    uint8_t status = request_status(link);
    if (record == NULL) return false;
    switch (record->paid_by) {
    case INVOICES_PAID_BY_REQUEST: return status == MONEY_INVOICES_REQUEST_REQUESTED || status == MONEY_INVOICES_REQUEST_PAID;
    case INVOICES_PAID_BY_LEDGER: return entry_live(link);
    case INVOICES_PAID_ELSEWHERE: return true;
    default: return false;
    }
}

static uint8_t linked_state(const money_invoices_record *record, const money_invoices_link *link) {
    if (record->paid_by == INVOICES_PAID_BY_REQUEST && request_status(link) == MONEY_INVOICES_REQUEST_REQUESTED) {
        return INVOICES_PAY_REQUESTED;
    }
    return INVOICES_PAY_PAID;
}

uint8_t money_invoices_pay_state(const money_invoices_slice *slice, uint32_t invoice, const money_invoices_link *link) {
    const money_invoices_record *record = read_record(slice, invoice);
    if (record == NULL || record->kind == INVOICES_KIND_CREDIT_NOTE) return INVOICES_PAY_NOT_PAYABLE;
    if (money_invoices_link_live(slice, invoice, link)) return linked_state(record, link);
    return (record->flags & INVOICES_FLAG_PRINTED_PAID) != 0 ? INVOICES_PAY_PAID : INVOICES_PAY_UNPAID;
}

bool money_invoices_notify_dates_hold(const money_invoices_slice *slice, uint32_t invoice, int32_t today) {
    const money_invoices_record *record = read_record(slice, invoice);
    int32_t due;
    if (record == NULL) return false;
    if (record->kind != INVOICES_KIND_INVOICE && record->kind != INVOICES_KIND_DEBIT_NOTE) return false;
    due = money_invoices_due_day(slice, invoice);
    if (due == 0 || today <= due) return false;
    return due >= money_invoices_found_day(slice, invoice) && (int64_t)today <= (int64_t)due + MONEY_INVOICES_NOTIFY_WINDOW_DAYS;
}

bool money_invoices_should_notify(const money_invoices_slice *slice, uint32_t invoice, int32_t today,
                                  const money_invoices_link *link) {
    if (!money_invoices_notify_dates_hold(slice, invoice, today)) return false;
    return money_invoices_pay_state(slice, invoice, link) == INVOICES_PAY_UNPAID;
}

static void page_add(money_invoices_page *page, uint32_t invoice) {
    size_t index = page->matched;
    if (index >= page->skip && index - page->skip < page->capacity) page->ids[index - page->skip] = invoice;
    page->matched++;
}

static size_t page_written(const money_invoices_page *page) {
    size_t after = page->matched > page->skip ? page->matched - page->skip : 0;
    return after < page->capacity ? after : page->capacity;
}

size_t money_invoices_waiting(const money_invoices_slice *slice, bool include_unreadable, money_invoices_page *page) {
    if (page == NULL) return 0;
    page->matched = 0;
    if (slice == NULL || page->ids == NULL) return 0;
    for (uint32_t invoice = 1; invoice <= money_invoices_used(slice); invoice++) {
        uint8_t state = money_invoices_state_of(slice, invoice);
        if (state == INVOICES_NEW || (include_unreadable && state == INVOICES_UNREADABLE)) page_add(page, invoice);
    }
    return page_written(page);
}

static size_t linked_to(const money_invoices_slice *slice, uint8_t paid_by, uint32_t reference, money_invoices_page *page) {
    page->matched = 0;
    if (slice == NULL || page->ids == NULL || reference == 0) return 0;
    for (uint32_t invoice = 1; invoice <= money_invoices_used(slice); invoice++) {
        const money_invoices_record *record = &slice->records[invoice - 1u];
        if (record->paid_by == paid_by && record->paid_ref == reference) page_add(page, invoice);
    }
    return page->matched;
}

size_t money_invoices_of_request(const money_invoices_slice *slice, uint32_t request, uint32_t *ids, size_t capacity) {
    money_invoices_page page = {.ids = ids, .capacity = capacity, .skip = 0, .matched = 0};
    return linked_to(slice, INVOICES_PAID_BY_REQUEST, request, &page);
}

size_t money_invoices_of_ledger_entry(const money_invoices_slice *slice, uint32_t entry, uint32_t *ids, size_t capacity) {
    money_invoices_page page = {.ids = ids, .capacity = capacity, .skip = 0, .matched = 0};
    return linked_to(slice, INVOICES_PAID_BY_LEDGER, entry, &page);
}

bool money_invoices_space_of(const money_invoices_slice *slice, money_invoices_space *space) {
    uint32_t ibans;
    if (slice == NULL || space == NULL) return false;
    ibans = slice->n_ibans < MONEY_INVOICES_IBANS_CAP ? slice->n_ibans : MONEY_INVOICES_IBANS_CAP;
    space->records_free = MONEY_INVOICES_CAP - money_invoices_used(slice);
    space->ibans_free = MONEY_INVOICES_IBANS_CAP - ibans;
    space->text_free = money_invoices_pool_free(slice);
    space->reserved = 0;
    return true;
}
