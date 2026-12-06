#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/view_match/src/view_match_glue.h"

static const char *const view_match_request_words[] = {"unknown", "requested", "paid", "cancelled"};
static const char *const view_match_item_words[] = {"item ", "line ", "cash entry ", "invoice ", "request ", "reason "};

void view_match_put_item(rows *builder, uint8_t kind, uint32_t ref) {
    rows_literal(builder, view_match_item_words[kind <= BOOKS_MEMBER_REASON ? kind : 0]);
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, ref);
}

static void view_match_put_invoice_text(rows *builder, core_str_t value, uint8_t key, const char *missing) {
    if (value.len == 0u) {
        rows_literal(builder, missing);
        return;
    }
    rows_text(builder, key, value);
}

static void view_match_put_gross(rows *builder, const money_invoices_record *record) {
    if (record == NULL || record->gross_cents == 0) {
        rows_literal(builder, "gross not read");
        return;
    }
    words_put_money(builder, VIEW_MATCH_KEY_AMOUNT, record->gross_cents, record->currency);
}

void view_match_put_invoice_line(rows *builder, const view_match_subject *subject, uint32_t invoice) {
    const money_invoices_slice *slice = subject->reads.invoices;
    const money_invoices_record *record = money_invoices_record_of(slice, invoice);
    int64_t open = view_match_sub(money_invoices_gross_cents(slice, invoice),
                                  recon_invoice_allocated(subject->reads.matches, invoice));
    rows_begin(builder, VIEW_MATCH_SHAPE_LINE);
    rows_literal(builder, "Invoice ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, invoice);
    rows_literal(builder, " | ");
    view_match_put_invoice_text(builder, money_invoices_text_of(slice, invoice, INVOICES_FIELD_SUPPLIER),
                                VIEW_MATCH_KEY_SUPPLIER, "(supplier not read)");
    rows_literal(builder, " | ");
    view_match_put_invoice_text(builder, money_invoices_text_of(slice, invoice, INVOICES_FIELD_NUMBER),
                                VIEW_MATCH_KEY_INVOICE_NUMBER, "none");
    rows_literal(builder, " | ");
    view_match_put_gross(builder, record);
    rows_literal(builder, " | now ");
    words_put_euro(builder, VIEW_MATCH_KEY_AMOUNT, open);
    rows_literal(builder, " open\n");
}

void view_match_put_request_line(rows *builder, const view_match_subject *subject, uint32_t request) {
    const money_bank_request *record = money_bank_request_of(subject->reads.bank, request);
    money_bank_request_status status = money_bank_request_state(subject->reads.bank, request, NULL);
    rows_begin(builder, VIEW_MATCH_SHAPE_LINE);
    rows_literal(builder, "Request ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, request);
    rows_literal(builder, " | ");
    words_put_euro(builder, VIEW_MATCH_KEY_AMOUNT, record == NULL ? 0 : record->amount_cents);
    rows_literal(builder, " | ");
    rows_literal(builder, view_match_request_words[status <= MONEY_BANK_CANCELLED ? status : 0]);
    rows_literal(builder, "\n");
}

static void view_match_put_person(rows *builder, const view_match_subject *subject, uint32_t person) {
    core_str_t name = {NULL, 0};
    if (person == 0u) {
        rows_literal(builder, "nobody");
        return;
    }
    name = money_venue_person_name(subject->reads.venue, person);
    if (name.len > 0u) {
        rows_text(builder, VIEW_MATCH_KEY_PERSON, name);
        return;
    }
    rows_literal(builder, "person ");
    rows_unsigned(builder, VIEW_MATCH_KEY_NUMBER, person);
}

static void view_match_put_why_words(rows *builder, const view_match_subject *subject, const view_match_why *why) {
    rows_text(builder, VIEW_MATCH_KEY_TEXT, recon_reason_name(why->reason));
    if (why->undocumented != 0u) {
        rows_literal(builder, " ");
        rows_text(builder, VIEW_MATCH_KEY_TEXT, recon_undocumented_name(why->undocumented));
    }
    if (why->night != 0) {
        rows_literal(builder, " night ");
        words_put_date(builder, VIEW_MATCH_KEY_DATE, why->night);
    }
    if (why->payee == 0u) return;
    rows_literal(builder, " payee ");
    view_match_put_person(builder, subject, why->payee);
}

void view_match_put_why(rows *builder, const view_match_subject *subject, const view_match_why *why) {
    rows_literal(builder, "reason ");
    view_match_put_why_words(builder, subject, why);
}

void view_match_put_reason_line(rows *builder, const view_match_subject *subject, const recon_member *member) {
    view_match_why why = {member->reason, member->undocumented, member->night, member->payee};
    rows_begin(builder, VIEW_MATCH_SHAPE_LINE);
    rows_literal(builder, "Reason ");
    view_match_put_why_words(builder, subject, &why);
    rows_literal(builder, " ");
    words_put_euro(builder, VIEW_MATCH_KEY_AMOUNT, member->amount_cents);
    rows_literal(builder, "\n");
}

void view_match_put_documents(rows *builder, const view_match_subject *subject, const recon_member *const *members,
                              size_t count) {
    for (size_t place = 0; place < count; place++) view_match_put_money_line(builder, subject, members[place]->kind, members[place]->ref);
    for (size_t place = 0; place < count; place++) {
        if (members[place]->kind == BOOKS_MEMBER_INVOICE) view_match_put_invoice_line(builder, subject, members[place]->ref);
    }
    for (size_t place = 0; place < count; place++) {
        if (members[place]->kind == BOOKS_MEMBER_REQUEST) view_match_put_request_line(builder, subject, members[place]->ref);
    }
}
