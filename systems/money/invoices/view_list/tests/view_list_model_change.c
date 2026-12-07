#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/invoices/view_list/tests/view_list_model.h"

static void put_refusal(model_text *text, const char *what, uint8_t reason) {
    if (reason == INVOICES_REJECT_TEXTS_FULL) {
        view_list_model_put(text, "Refused: the invoice text space is full; nothing changed.\n");
        return;
    }
    view_list_model_put(text, "Refused: ");
    view_list_model_put(text, what);
    view_list_model_put(text, " is not valid (reason ");
    model_put_u64(text, reason);
    view_list_model_put(text, "); nothing changed.\n");
}

static void put_request_refusal(model_text *text, const model_world *world, uint32_t invoice, bool correction) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    static const char *const words[] = {"unknown", "requested", "paid", "cancelled"};
    view_list_model_put(text, "Refused: invoice ");
    model_put_u64(text, invoice);
    view_list_model_put(text, " is in payment request ");
    model_put_u64(text, record->paid_ref);
    view_list_model_put(text, correction ? " (" : ", which is ");
    view_list_model_put(text, words[model_request_status(world, record->paid_ref)]);
    view_list_model_put(text, correction ? "); its supplier EIK, IBAN, gross, currency and kind cannot change while it stands. Nothing changed.\n"
                               : "; cancel the request in the bank tools first. Nothing changed.\n");
}

static void correct(const model_call *call, model_text *text) {
    const invoices_answered_list *answered = call->answered;
    if (answered->outcome == INVOICES_OUTCOME_REFUSED) {
        if (answered->refusal == INVOICES_REJECT_REQUEST_ACTIVE) {
            put_request_refusal(text, call->world, answered->invoice, true);
        } else {
            put_refusal(text, "the correction", answered->refusal);
        }
        return;
    }
    if (answered->result == INVOICES_RESULT_UNCHANGED) {
        view_list_model_put(text, "Nothing to correct: invoice ");
        model_put_u64(text, answered->invoice);
        view_list_model_put(text, " already has these values.\n");
    } else {
        view_list_model_put(text, "Corrected invoice ");
        model_put_u64(text, answered->invoice);
        view_list_model_put(text, ": ");
        model_put_names(text, answered->given);
        view_list_model_put(text, (answered->flags & INVOICES_LIST_WAS_MARKED) != 0 ? ". It was marked not an invoice; it is an invoice again.\n" : ".\n");
    }
    model_put_invoice_line(text, call->world, answered->invoice);
    if ((answered->flags & INVOICES_LIST_IBANS_FULL) != 0) view_list_model_put(text, "Warning: the IBAN was not recorded: the list of IBANs is full (1024).\n");
    model_put_checks(text, call->world, answered->invoice);
    if (answered->result == INVOICES_RESULT_DONE) model_put_warning(text, call->world);
}

static void link_refused(const model_call *call, model_text *text) {
    const invoices_answered_list *answered = call->answered;
    uint8_t reason = answered->refusal;
    if (reason == INVOICES_REJECT_NOT_PAYABLE) {
        bool read = money_invoices_state_of(call->world->invoices, answered->invoice) == INVOICES_READ;
        view_list_model_put(text, "Refused: invoice ");
        model_put_u64(text, answered->invoice);
        view_list_model_put(text, " is not a read invoice that can be paid (");
        if (read && money_invoices_record_of(call->world->invoices, answered->invoice)->kind == INVOICES_KIND_CREDIT_NOTE) {
            view_list_model_put(text, "a credit note");
        } else {
            model_put_state(text, call->world, answered->invoice);
        }
        view_list_model_put(text, "); nothing changed.\n");
    } else if (reason == INVOICES_REJECT_UNUSABLE) {
        view_list_model_put(text, "Refused: cash entry ");
        model_put_u64(text, answered->entry);
        view_list_model_put(text, " is voided or is not cash taken out; nothing changed.\n");
    } else if (reason == INVOICES_REJECT_ALREADY_LINKED) {
        view_list_model_put(text, "Refused: invoice ");
        model_put_u64(text, answered->invoice);
        view_list_model_put(text, " is already ");
        model_put_pay(text, call->world, answered->invoice);
        view_list_model_put(text, "; unlink it first with unlink_invoice_payment. Nothing changed.\n");
    } else {
        put_refusal(text, "the link", reason);
    }
}

static void link_head(const invoices_answered_list *answered, model_text *text) {
    if (answered->result == INVOICES_RESULT_UNCHANGED) {
        view_list_model_put(text, "Already linked; nothing changed.\n");
    } else if (answered->entry != 0) {
        view_list_model_put(text, "Linked invoice ");
        model_put_u64(text, answered->invoice);
        view_list_model_put(text, " to cash entry ");
        model_put_u64(text, answered->entry);
        view_list_model_put(text, ": paid in cash.\n");
    } else {
        view_list_model_put(text, "Marked invoice ");
        model_put_u64(text, answered->invoice);
        view_list_model_put(text, " as paid elsewhere.\n");
    }
}

static void link_entry(const model_call *call, model_text *text) {
    uint32_t number = call->answered->entry;
    const money_ledger_shared_record *entry = money_ledger_shared_entry(call->world->ledger, number);
    model_put_cash_entry(text, call->world, number, false);
    if (entry == NULL || model_linked_euro(call->world, number) == entry->amount_cents) return;
    view_list_model_put(text, "Warning: cash entry ");
    model_put_u64(text, number);
    view_list_model_put(text, " is ");
    model_put_euro(text, entry->amount_cents);
    view_list_model_put(text, " but the invoices linked to it come to ");
    model_put_euro(text, model_linked_euro(call->world, number));
    view_list_model_put(text, ".\n");
}

static void link(const model_call *call, model_text *text) {
    const invoices_answered_list *answered = call->answered;
    if (answered->outcome == INVOICES_OUTCOME_REFUSED) {
        link_refused(call, text);
        return;
    }
    link_head(answered, text);
    model_put_invoice_line(text, call->world, answered->invoice);
    if (answered->entry != 0) link_entry(call, text);
    if ((answered->flags & INVOICES_LIST_TEXT_INCOMPLETE) != 0) view_list_model_put(text, "Warning: the note was not recorded completely.\n");
    if (answered->result == INVOICES_RESULT_DONE) model_put_warning(text, call->world);
}

static void put_cancelled(model_text *text, uint32_t request) {
    view_list_model_put(text, "; request ");
    model_put_u64(text, request);
    view_list_model_put(text, " was cancelled");
}

static void put_was(model_text *text, const model_call *call) {
    const invoices_answered_list *answered = call->answered;
    bool noted = model_slot_text(call->world, answered->invoice, 20).len > 0 ||
                 model_missing_text(call->world, answered->invoice, 20);
    if (answered->pay_before == INVOICES_PAY_NOT_PAYABLE) {
        view_list_model_put(text, "credit note, nothing to pay");
    } else if (answered->pay_before == INVOICES_PAY_UNPAID) {
        view_list_model_put(text, "unpaid");
        if (answered->entry != 0) {
            view_list_model_put(text, "; cash entry ");
            model_put_u64(text, answered->entry);
            view_list_model_put(text, " was voided");
        } else {
            put_cancelled(text, answered->request);
        }
    } else if (answered->entry != 0 && model_entry_live(call->world, answered->entry)) {
        view_list_model_put(text, "paid in cash (cash entry ");
        model_put_u64(text, answered->entry);
        view_list_model_put(text, ")");
    } else if (answered->entry == 0 && noted) {
        view_list_model_put(text, "paid elsewhere: ");
        model_put_or(text, model_slot_text(call->world, answered->invoice, 20),
                     model_missing_text(call->world, answered->invoice, 20), "");
    } else {
        view_list_model_put(text, "paid on the document");
    }
}

static void unlink_payment(const model_call *call, model_text *text) {
    const invoices_answered_list *answered = call->answered;
    if (answered->outcome == INVOICES_OUTCOME_REFUSED) {
        if (answered->refusal == INVOICES_REJECT_NOT_LINKED) {
            view_list_model_put(text, "Refused: invoice ");
            model_put_u64(text, answered->invoice);
            view_list_model_put(text, " has no payment link; nothing changed.\n");
        } else if (answered->refusal == INVOICES_REJECT_REQUEST_ACTIVE) {
            put_request_refusal(text, call->world, answered->invoice, false);
        } else {
            put_refusal(text, "the link", answered->refusal);
        }
        return;
    }
    view_list_model_put(text, "Unlinked invoice ");
    model_put_u64(text, answered->invoice);
    view_list_model_put(text, "; it was ");
    put_was(text, call);
    view_list_model_put(text, ".\n");
    model_put_invoice_line(text, call->world, answered->invoice);
    model_put_warning(text, call->world);
}

static void mark_refused(const model_call *call, model_text *text) {
    const invoices_answered_list *answered = call->answered;
    const money_invoices_record *record = money_invoices_record_of(call->world->invoices, answered->invoice);
    if (answered->refusal == INVOICES_REJECT_LINKED) {
        view_list_model_put(text, "Refused: invoice ");
        model_put_u64(text, answered->invoice);
        view_list_model_put(text, " has a payment link (");
        model_put_pay(text, call->world, answered->invoice);
        view_list_model_put(text, "); unlink it first. Nothing changed.\n");
    } else if (answered->refusal == INVOICES_REJECT_ALREADY_MARKED) {
        view_list_model_put(text, "Refused: invoice ");
        model_put_u64(text, answered->invoice);
        view_list_model_put(text, " is already marked not an invoice (by ");
        model_put_person(text, call->world, record->decided_by);
        view_list_model_put(text, " ");
        model_put_time(text, record->decided_utc);
        view_list_model_put(text, ": ");
        model_put_or(text, model_slot_text(call->world, answered->invoice, 20),
                     model_missing_text(call->world, answered->invoice, 20), "");
        view_list_model_put(text, "); nothing changed.\n");
    } else {
        put_refusal(text, "the mark", answered->refusal);
    }
}

static void mark(const model_call *call, model_text *text) {
    const invoices_answered_list *answered = call->answered;
    if (answered->outcome == INVOICES_OUTCOME_REFUSED) {
        mark_refused(call, text);
        return;
    }
    view_list_model_put(text, "Marked invoice ");
    model_put_u64(text, answered->invoice);
    view_list_model_put(text, " as not an invoice.\n");
    model_put_file_line(text, call->world, answered->invoice);
    if ((answered->flags & INVOICES_LIST_TEXT_INCOMPLETE) != 0) view_list_model_put(text, "Warning: the reason was not recorded completely.\n");
    model_put_warning(text, call->world);
}

bool view_list_model_change(const model_call *call, model_text *text, bool *is_error) {
    uint16_t tool = call->answered->call.ticket.tool;
    *is_error = call->answered->outcome == INVOICES_OUTCOME_REFUSED;
    if (tool == 5) correct(call, text);
    if (tool == 6) link(call, text);
    if (tool == 7) unlink_payment(call, text);
    if (tool == 8) mark(call, text);
    return true;
}
