#include <stdbool.h>
#include <stdint.h>

#include "systems/money/invoices/view_list/src/view_list_glue.h"

core_str_t view_list_text(const view_list_subject *subject, uint32_t invoice, uint8_t field) {
    core_str_t text = money_invoices_text_of(subject->invoices, invoice, field);
    size_t limit = view_list_text_limit(field);
    if (text.len > limit) text.len = limit;
    return text;
}

bool view_list_text_missing(const view_list_subject *subject, uint32_t invoice, uint8_t field) {
    const money_invoices_record *record = money_invoices_record_of(subject->invoices, invoice);
    return record != NULL && (record->text_missing & view_list_missing_bit(field)) != 0;
}

void view_list_put_note(rows *builder, const view_list_subject *subject, uint32_t invoice, uint8_t field) {
    view_list_put_or(builder, view_list_text(subject, invoice, field), view_list_text_missing(subject, invoice, field), "");
}

void view_list_put_text_field(rows *builder, const view_list_subject *subject, view_list_ref ref, const char *fallback) {
    view_list_put_or(builder, view_list_text(subject, ref.invoice, ref.field),
                     view_list_text_missing(subject, ref.invoice, ref.field), fallback);
}

void view_list_put_code(rows *builder, const view_list_subject *subject, uint32_t invoice, uint8_t field) {
    view_list_put_or(builder, money_invoices_code(subject->invoices, invoice, field), false, "none");
}

uint8_t view_list_request_status(const view_list_subject *subject, uint32_t request) {
    return (uint8_t)money_bank_request_state(subject->bank, request, NULL);
}

bool view_list_entry_live(const view_list_subject *subject, uint32_t entry) {
    const money_ledger_shared_record *record = money_ledger_shared_entry(subject->ledger, entry);
    return record != NULL && (record->flags & LEDGER_SHARED_FLAG_VOIDED) == 0;
}

money_invoices_link view_list_link_of(const view_list_subject *subject, uint32_t invoice) {
    money_invoices_link link = {.request_status = MONEY_INVOICES_REQUEST_UNKNOWN, .entry_live = 0};
    const money_invoices_record *record = money_invoices_record_of(subject->invoices, invoice);
    if (record == NULL) return link;
    if (record->paid_by == INVOICES_PAID_BY_REQUEST) link.request_status = view_list_request_status(subject, record->paid_ref);
    if (record->paid_by == INVOICES_PAID_BY_LEDGER) link.entry_live = view_list_entry_live(subject, record->paid_ref) ? 1u : 0u;
    return link;
}

uint8_t view_list_pay_state(const view_list_subject *subject, uint32_t invoice) {
    money_invoices_link link = view_list_link_of(subject, invoice);
    return money_invoices_pay_state(subject->invoices, invoice, &link);
}

void view_list_put_request_word(rows *builder, uint8_t status) {
    switch (status) {
    case MONEY_INVOICES_REQUEST_REQUESTED: rows_literal(builder, "requested"); break;
    case MONEY_INVOICES_REQUEST_PAID: rows_literal(builder, "paid"); break;
    case MONEY_INVOICES_REQUEST_CANCELLED: rows_literal(builder, "cancelled"); break;
    default: rows_literal(builder, "unknown"); break;
    }
}

static void view_list_put_marked(rows *builder, const view_list_subject *subject, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(subject->invoices, invoice);
    rows_literal(builder, "not an invoice, marked by ");
    view_list_put_person(builder, subject, record->decided_by);
    rows_literal(builder, " ");
    view_list_put_time(builder, record->decided_utc);
    rows_literal(builder, ": ");
    view_list_put_note(builder, subject, invoice, INVOICES_FIELD_PERSON_NOTE);
}

typedef struct {
    const char *word;
    bool note;
} view_list_state_text;

static const view_list_state_text view_list_state_texts[INVOICES_SKIPPED + 1] = {
    [0] = {"unknown", false},
    [INVOICES_NEW] = {"waiting to be read", false},
    [INVOICES_READ] = {"read", false},
    [INVOICES_UNREADABLE] = {"unreadable: ", true},
    [INVOICES_NOT_INVOICE] = {"not an invoice: ", true},
    [INVOICES_SKIPPED] = {"skipped: ", true},
};

void view_list_put_state(rows *builder, const view_list_subject *subject, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(subject->invoices, invoice);
    uint8_t state = money_invoices_state_of(subject->invoices, invoice);
    const view_list_state_text *text = &view_list_state_texts[state <= INVOICES_SKIPPED ? state : 0];
    if (state == INVOICES_NOT_INVOICE && record->verdict == MONEY_INVOICES_VERDICT_NOT_INVOICE) {
        view_list_put_marked(builder, subject, invoice);
        return;
    }
    rows_literal(builder, text->word);
    if (text->note) view_list_put_note(builder, subject, invoice, INVOICES_FIELD_READER_NOTE);
}

static void view_list_put_numbered(rows *builder, const char *before, uint32_t number, const char *after) {
    rows_literal(builder, before);
    view_list_put_id(builder, number);
    rows_literal(builder, after);
}

static bool view_list_put_request_link(rows *builder, const view_list_subject *subject, uint32_t request) {
    uint8_t status = view_list_request_status(subject, request);
    if (status == MONEY_INVOICES_REQUEST_PAID) view_list_put_numbered(builder, "paid by bank (request ", request, ")");
    if (status == MONEY_INVOICES_REQUEST_REQUESTED) view_list_put_numbered(builder, "payment requested (request ", request, ")");
    return status == MONEY_INVOICES_REQUEST_PAID || status == MONEY_INVOICES_REQUEST_REQUESTED;
}

static bool view_list_put_live_link(rows *builder, const view_list_subject *subject, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(subject->invoices, invoice);
    switch (record->paid_by) {
    case INVOICES_PAID_BY_REQUEST: return view_list_put_request_link(builder, subject, record->paid_ref);
    case INVOICES_PAID_BY_LEDGER:
        if (!view_list_entry_live(subject, record->paid_ref)) return false;
        view_list_put_numbered(builder, "paid in cash (cash entry ", record->paid_ref, ")");
        return true;
    case INVOICES_PAID_ELSEWHERE:
        rows_literal(builder, "paid elsewhere: ");
        view_list_put_note(builder, subject, invoice, INVOICES_FIELD_PERSON_NOTE);
        return true;
    default: return false;
    }
}

void view_list_put_pay(rows *builder, const view_list_subject *subject, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(subject->invoices, invoice);
    if (view_list_pay_state(subject, invoice) == INVOICES_PAY_NOT_PAYABLE) {
        rows_literal(builder, "credit note, nothing to pay");
        return;
    }
    if (view_list_put_live_link(builder, subject, invoice)) return;
    if ((record->flags & INVOICES_FLAG_PRINTED_PAID) != 0) {
        rows_literal(builder, "paid on the document");
        return;
    }
    rows_literal(builder, "unpaid");
    if (record->paid_by == INVOICES_PAID_BY_REQUEST) view_list_put_numbered(builder, "; request ", record->paid_ref, " was cancelled");
    if (record->paid_by == INVOICES_PAID_BY_LEDGER) view_list_put_numbered(builder, "; cash entry ", record->paid_ref, " was voided");
}

void view_list_put_due(rows *builder, const view_list_subject *subject, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(subject->invoices, invoice);
    int32_t due = money_invoices_due_day(subject->invoices, invoice);
    if (due == 0) {
        rows_literal(builder, "due unknown");
        return;
    }
    rows_literal(builder, "due ");
    view_list_put_date(builder, due);
    if (record->due_day == 0) rows_literal(builder, " (none printed)");
    if (subject->today <= due || view_list_pay_state(subject, invoice) != INVOICES_PAY_UNPAID) return;
    rows_literal(builder, " (");
    view_list_put_count(builder, (uint64_t)((int64_t)subject->today - due), "day overdue", "days overdue");
    rows_literal(builder, ")");
}
