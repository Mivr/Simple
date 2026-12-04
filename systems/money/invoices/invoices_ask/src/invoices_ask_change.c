#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/view/argtext/argtext.h"
#include "systems/money/invoices/invoices_ask/src/invoices_ask_glue.h"

enum { INVOICES_ASK_CORRECT_KEYS = 17, INVOICES_ASK_LINK_KEYS = 3, INVOICES_ASK_MARK_KEYS = 2, INVOICES_ASK_CORRECT_TEXTS = 3 };

static const char invoices_ask_invoice_required[] = "invoice_id: required.";

static const char *const invoices_ask_correct_names[INVOICES_ASK_CORRECT_KEYS] = {
    "invoice_id",     "supplier_name",  "supplier_eik", "supplier_vat_number", "iban",           "bic",
    "invoice_number", "issue_date",     "tax_event_date", "due_date",          "net",            "vat",
    "gross",          "currency",       "payment_method", "document_kind",     "paid_on_document"};
static const char *const invoices_ask_link_names[INVOICES_ASK_LINK_KEYS] = {"invoice_id", "cash_entry_id",
                                                                            "paid_elsewhere"};
static const char *const invoices_ask_unlink_names[1] = {"invoice_id"};
static const char *const invoices_ask_mark_names[INVOICES_ASK_MARK_KEYS] = {"invoice_id", "reason"};

static const args_field invoices_ask_entry_field = {.name = "cash_entry_id",
                                                    .wrong = "cash_entry_id: give a whole number from 1 to 6144.",
                                                    .low = 1, .high = INVOICES_LEDGER_ENTRY_MAX};
static const args_field invoices_ask_elsewhere_field = {
    .name = "paid_elsewhere", .wrong = "paid_elsewhere: give 1 to 160 bytes of text without line breaks.", .low = 1,
    .high = INVOICES_NOTE_MAX};
static const args_field invoices_ask_mark_reason_field = {
    .name = "reason", .missing = "reason: required.", .wrong = "reason: give 1 to 160 bytes of text without line breaks.",
    .low = 1, .high = INVOICES_NOTE_MAX};

static void invoices_ask_correct_values(const invoices_ask_values *values, invoices_correct *request) {
    request->issued_day = values->days[0];
    request->tax_day = values->days[1];
    request->due_day = values->days[2];
    request->net_cents = values->cents[0];
    request->vat_cents = values->cents[1];
    request->gross_cents = values->cents[2];
    request->fields = values->given;
    request->currency = values->currency;
    request->kind = values->kind;
    request->method = values->method;
    request->flags = values->flags;
    invoices_ask_copy_code(request->eik, &request->eik_len, values->words[INVOICES_FIELD_EIK - 1], INVOICES_EIK_MAX);
    invoices_ask_copy_code(request->bic, &request->bic_len, values->words[INVOICES_FIELD_BIC - 1], INVOICES_BIC_MAX);
    invoices_ask_copy_code(request->iban, &request->iban_len, values->words[INVOICES_FIELD_IBAN - 1], INVOICES_IBAN_MAX);
}

static void invoices_ask_send_correct(const invoices_ask_run *run, uint32_t invoice, const invoices_ask_values *values) {
    core_str_t parts[INVOICES_ASK_CORRECT_TEXTS] = {values->words[INVOICES_FIELD_SUPPLIER - 1],
                                                    values->words[INVOICES_FIELD_NUMBER - 1],
                                                    values->words[INVOICES_FIELD_VAT_NO - 1]};
    invoices_correct request = {.call = *run->call, .invoice = invoice, .supplier_len = (uint16_t)parts[0].len,
                                .number_len = (uint16_t)parts[1].len, .vat_no_len = (uint16_t)parts[2].len};
    uint32_t tail_bytes = (uint32_t)(parts[0].len + parts[1].len + parts[2].len);
    invoices_ask_correct_values(values, &request);
    invoices_ask_commit(run->out, invoices_ask_emit_invoices_correct(run->out, &request, tail_bytes), parts,
                        INVOICES_ASK_CORRECT_TEXTS);
}

void invoices_ask_correct(const invoices_ask_run *run) {
    invoices_ask_values values;
    uint32_t invoice = 0;
    memset(&values, 0, sizeof values);
    values.clearing = 1;
    if (invoices_ask_keys(run, invoices_ask_correct_names, INVOICES_ASK_CORRECT_KEYS)) {
        (void)invoices_ask_invoice(run, invoices_ask_invoice_required, &invoice);
        invoices_ask_values_read(run, true, &values);
        if (values.given == 0u) args_fail(run->reader, "give at least one field to correct.");
    }
    if (invoices_ask_settled(run)) return;
    invoices_ask_send_correct(run, invoice, &values);
}

static void invoices_ask_cash_entry(const invoices_ask_run *run, uint64_t *entry) {
    if (args_u64(run->reader, &invoices_ask_entry_field, entry) != ARGS_GIVEN) return;
    if (!invoices_ask_bound(run) || money_ledger_shared_entry(run->ledger, (uint32_t)*entry) != NULL) return;
    invoices_ask_fail_number(run, "cash_entry_id: no entry ", *entry, " in the cash ledger.");
}

static void invoices_ask_send_link(const invoices_ask_run *run, uint32_t invoice, uint64_t entry, core_str_t note) {
    invoices_link_payment request = {.call = *run->call, .invoice = invoice, .entry = (uint32_t)entry,
                                     .note_len = (uint16_t)note.len,
                                     .paid_by = entry != 0u ? INVOICES_PAID_BY_LEDGER : INVOICES_PAID_ELSEWHERE};
    invoices_ask_commit(run->out, invoices_ask_emit_invoices_link_payment(run->out, &request, (uint32_t)note.len), &note,
                        1);
}

void invoices_ask_link(const invoices_ask_run *run) {
    uint32_t invoice = 0;
    uint64_t entry = 0;
    core_str_t note = {NULL, 0};
    if (invoices_ask_keys(run, invoices_ask_link_names, INVOICES_ASK_LINK_KEYS)) {
        args_rc noted = ARGS_ABSENT;
        (void)invoices_ask_invoice(run, invoices_ask_invoice_required, &invoice);
        invoices_ask_cash_entry(run, &entry);
        noted = argtext_printable(run->reader, &invoices_ask_elsewhere_field, &note);
        if ((entry != 0u) == (noted == ARGS_GIVEN)) args_fail(run->reader, "give either cash_entry_id or paid_elsewhere.");
    }
    if (invoices_ask_settled(run)) return;
    invoices_ask_send_link(run, invoice, entry, note);
}

void invoices_ask_unlink(const invoices_ask_run *run) {
    uint32_t invoice = 0;
    if (invoices_ask_keys(run, invoices_ask_unlink_names, 1)) {
        (void)invoices_ask_invoice(run, invoices_ask_invoice_required, &invoice);
    }
    if (invoices_ask_settled(run)) return;
    (void)invoices_ask_emit_invoices_unlink_payment(run->out, &(invoices_unlink_payment){.call = *run->call, .invoice = invoice});
}

void invoices_ask_mark(const invoices_ask_run *run) {
    uint32_t invoice = 0;
    core_str_t reason = {NULL, 0};
    invoices_mark_not_invoice request;
    if (invoices_ask_keys(run, invoices_ask_mark_names, INVOICES_ASK_MARK_KEYS)) {
        (void)invoices_ask_invoice(run, invoices_ask_invoice_required, &invoice);
        (void)argtext_printable(run->reader, &invoices_ask_mark_reason_field, &reason);
    }
    if (invoices_ask_settled(run)) return;
    memset(&request, 0, sizeof request);
    request.call = *run->call;
    request.invoice = invoice;
    request.note_len = (uint16_t)reason.len;
    invoices_ask_commit(run->out, invoices_ask_emit_invoices_mark_not_invoice(run->out, &request, (uint32_t)reason.len),
                        &reason, 1);
}
