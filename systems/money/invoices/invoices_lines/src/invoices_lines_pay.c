#include <stdbool.h>
#include <stdint.h>

#include "systems/money/invoices/invoices_lines/invoices_lines.h"

core_str_t invoices_lines_text(const invoices_lines_world *world, uint32_t invoice, uint8_t field) {
    core_str_t text = money_invoices_text_of(world->invoices, invoice, field);
    size_t limit = invoices_lines_text_limit(field);
    if (text.len > limit) text.len = limit;
    return text;
}

bool invoices_lines_text_missing(const invoices_lines_world *world, uint32_t invoice, uint8_t field) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    return record != NULL && (record->text_missing & invoices_lines_missing_bit(field)) != 0;
}

void invoices_lines_put_note(rows *builder, const invoices_lines_world *world, uint32_t invoice, uint8_t field) {
    invoices_lines_put_or(builder, invoices_lines_text(world, invoice, field), invoices_lines_text_missing(world, invoice, field), "");
}

void invoices_lines_put_text_field(rows *builder, const invoices_lines_world *world, invoices_lines_ref ref, const char *fallback) {
    invoices_lines_put_or(builder, invoices_lines_text(world, ref.invoice, ref.field),
                     invoices_lines_text_missing(world, ref.invoice, ref.field), fallback);
}

void invoices_lines_put_code(rows *builder, const invoices_lines_world *world, uint32_t invoice, uint8_t field) {
    invoices_lines_put_or(builder, money_invoices_code(world->invoices, invoice, field), false, "none");
}

uint8_t invoices_lines_request_status(const invoices_lines_world *world, uint32_t request) {
    return (uint8_t)money_bank_request_state(world->bank, request, NULL);
}

bool invoices_lines_entry_live(const invoices_lines_world *world, uint32_t entry) {
    const money_ledger_shared_record *record = money_ledger_shared_entry(world->ledger, entry);
    return record != NULL && (record->flags & LEDGER_SHARED_FLAG_VOIDED) == 0;
}

money_invoices_link invoices_lines_link_of(const invoices_lines_world *world, uint32_t invoice) {
    money_invoices_link link = {.request_status = MONEY_INVOICES_REQUEST_UNKNOWN, .entry_live = 0};
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    if (record == NULL) return link;
    if (record->paid_by == INVOICES_PAID_BY_REQUEST) link.request_status = invoices_lines_request_status(world, record->paid_ref);
    if (record->paid_by == INVOICES_PAID_BY_LEDGER) link.entry_live = invoices_lines_entry_live(world, record->paid_ref) ? 1u : 0u;
    return link;
}

uint8_t invoices_lines_pay_state(const invoices_lines_world *world, uint32_t invoice) {
    money_invoices_link link = invoices_lines_link_of(world, invoice);
    return money_invoices_pay_state(world->invoices, invoice, &link);
}

void invoices_lines_put_request_word(rows *builder, uint8_t status) {
    switch (status) {
    case MONEY_INVOICES_REQUEST_REQUESTED: rows_literal(builder, "requested"); break;
    case MONEY_INVOICES_REQUEST_PAID: rows_literal(builder, "paid"); break;
    case MONEY_INVOICES_REQUEST_CANCELLED: rows_literal(builder, "cancelled"); break;
    default: rows_literal(builder, "unknown"); break;
    }
}

static void invoices_lines_put_marked(rows *builder, const invoices_lines_world *world, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    rows_literal(builder, "not an invoice, marked by ");
    invoices_lines_put_person(builder, world, record->decided_by);
    rows_literal(builder, " ");
    invoices_lines_put_time(builder, record->decided_utc);
    rows_literal(builder, ": ");
    invoices_lines_put_note(builder, world, invoice, INVOICES_FIELD_PERSON_NOTE);
}

typedef struct invoices_lines_state_text {
    const char *word;
    bool note;
} invoices_lines_state_text;

static const invoices_lines_state_text invoices_lines_state_texts[INVOICES_SKIPPED + 1] = {
    [0] = {"unknown", false},
    [INVOICES_NEW] = {"waiting to be read", false},
    [INVOICES_READ] = {"read", false},
    [INVOICES_UNREADABLE] = {"unreadable: ", true},
    [INVOICES_NOT_INVOICE] = {"not an invoice: ", true},
    [INVOICES_SKIPPED] = {"skipped: ", true},
};

void invoices_lines_put_state(rows *builder, const invoices_lines_world *world, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    uint8_t state = money_invoices_state_of(world->invoices, invoice);
    const invoices_lines_state_text *text = &invoices_lines_state_texts[state <= INVOICES_SKIPPED ? state : 0];
    if (state == INVOICES_NOT_INVOICE && record->verdict == MONEY_INVOICES_VERDICT_NOT_INVOICE) {
        invoices_lines_put_marked(builder, world, invoice);
        return;
    }
    rows_literal(builder, text->word);
    if (text->note) invoices_lines_put_note(builder, world, invoice, INVOICES_FIELD_READER_NOTE);
}

static void invoices_lines_put_numbered(rows *builder, const char *before, uint32_t number, const char *after) {
    rows_literal(builder, before);
    invoices_lines_put_id(builder, number);
    rows_literal(builder, after);
}

static bool invoices_lines_put_request_link(rows *builder, const invoices_lines_world *world, uint32_t request) {
    uint8_t status = invoices_lines_request_status(world, request);
    if (status == MONEY_INVOICES_REQUEST_PAID) invoices_lines_put_numbered(builder, "paid by bank (request ", request, ")");
    if (status == MONEY_INVOICES_REQUEST_REQUESTED) invoices_lines_put_numbered(builder, "payment requested (request ", request, ")");
    return status == MONEY_INVOICES_REQUEST_PAID || status == MONEY_INVOICES_REQUEST_REQUESTED;
}

static bool invoices_lines_put_live_link(rows *builder, const invoices_lines_world *world, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    switch (record->paid_by) {
    case INVOICES_PAID_BY_REQUEST: return invoices_lines_put_request_link(builder, world, record->paid_ref);
    case INVOICES_PAID_BY_LEDGER:
        if (!invoices_lines_entry_live(world, record->paid_ref)) return false;
        invoices_lines_put_numbered(builder, "paid in cash (cash entry ", record->paid_ref, ")");
        return true;
    case INVOICES_PAID_ELSEWHERE:
        rows_literal(builder, "paid elsewhere: ");
        invoices_lines_put_note(builder, world, invoice, INVOICES_FIELD_PERSON_NOTE);
        return true;
    default: return false;
    }
}

void invoices_lines_put_pay(rows *builder, const invoices_lines_world *world, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    if (invoices_lines_pay_state(world, invoice) == INVOICES_PAY_NOT_PAYABLE) {
        rows_literal(builder, "credit note, nothing to pay");
        return;
    }
    if (invoices_lines_put_live_link(builder, world, invoice)) return;
    if ((record->flags & INVOICES_FLAG_PRINTED_PAID) != 0) {
        rows_literal(builder, "paid on the document");
        return;
    }
    rows_literal(builder, "unpaid");
    if (record->paid_by == INVOICES_PAID_BY_REQUEST) invoices_lines_put_numbered(builder, "; request ", record->paid_ref, " was cancelled");
    if (record->paid_by == INVOICES_PAID_BY_LEDGER) invoices_lines_put_numbered(builder, "; cash entry ", record->paid_ref, " was voided");
}

void invoices_lines_put_due(rows *builder, const invoices_lines_world *world, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    int32_t due = money_invoices_due_day(world->invoices, invoice);
    if (due == 0) {
        rows_literal(builder, "due unknown");
        return;
    }
    rows_literal(builder, "due ");
    invoices_lines_put_date(builder, due);
    if (record->due_day == 0) rows_literal(builder, " (none printed)");
    if (world->today <= due || invoices_lines_pay_state(world, invoice) != INVOICES_PAY_UNPAID) return;
    rows_literal(builder, " (");
    invoices_lines_put_count(builder, (uint64_t)((int64_t)world->today - due), "day overdue", "days overdue");
    rows_literal(builder, ")");
}
