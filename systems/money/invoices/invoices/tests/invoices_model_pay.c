#include <string.h>

#include "systems/money/invoices/invoices/tests/invoices_model.h"

enum { SLOT_PERSON_NOTE = 6, COMMAND_PAYMENT = 6, COMMAND_MARK = 5 };

static bool model_payment_fields(const model_payment *payment, int64_t seconds) {
    bool referenced = payment->paid_by == 1 || payment->paid_by == 2;
    bool reference = referenced ? payment->reference != 0 : payment->reference == 0;
    bool note = payment->paid_by == 3 ? payment->note.length >= 1 && payment->note.length <= 160 && model_text_ok(payment->note)
                                      : payment->note.length == 0;
    return payment->paid_by <= 3 && payment->person != 0 && seconds > 0 && reference && note;
}

static bool model_target_known(const model_world *world, const model_payment *payment) {
    if (payment->paid_by == 2) return model_entry(world->ledger, payment->reference) != NULL;
    return payment->paid_by != 1 || invoices_model_request_status(world->bank, payment->reference) != 0;
}

static bool model_target_usable(const model_world *world, const model_payment *payment) {
    const money_ledger_shared_record *entry = model_entry(world->ledger, payment->reference);
    if (payment->paid_by == 1) return invoices_model_request_status(world->bank, payment->reference) != 3;
    if (payment->paid_by != 2) return true;
    return entry != NULL && (entry->flags & LEDGER_SHARED_FLAG_VOIDED) == 0 && entry->direction == LEDGER_SHARED_OUT;
}

static uint8_t model_link_problem(const model_world *world, const money_invoices_record *record, const model_payment *payment) {
    uint32_t need = model_need(world->invoices, payment->invoice, SLOT_PERSON_NOTE, payment->note.length);
    if (payment->paid_by != 3 && record->paid_by == payment->paid_by && record->paid_ref == payment->reference) return MODEL_SAME;
    if (invoices_model_state(record) != INVOICES_READ || record->kind == INVOICES_KIND_CREDIT_NOTE) return INVOICES_REJECT_NOT_PAYABLE;
    if (!model_target_usable(world, payment)) return INVOICES_REJECT_UNUSABLE;
    if (model_live(world, record)) return INVOICES_REJECT_ALREADY_LINKED;
    return model_free(world->invoices) < need ? INVOICES_REJECT_TEXTS_FULL : MODEL_VALID;
}

uint8_t model_payment_problem(const model_world *world, const model_payment *payment, int64_t seconds) {
    const money_invoices_record *record = model_record(world->invoices, payment->invoice);
    uint8_t status;
    if (!model_payment_fields(payment, seconds)) return INVOICES_REJECT_BAD_FIELD;
    if (record == NULL || !model_target_known(world, payment)) return INVOICES_REJECT_UNKNOWN;
    if (payment->paid_by != 0) return model_link_problem(world, record, payment);
    if (record->paid_by == 0) return INVOICES_REJECT_NOT_LINKED;
    status = record->paid_by == 1 ? invoices_model_request_status(world->bank, record->paid_ref) : 0;
    return status == 1 || status == 2 ? INVOICES_REJECT_REQUEST_ACTIVE : MODEL_VALID;
}

void model_payment_fact(model_output *output, const model_payment *payment) {
    invoices_payment_set made;
    memset(&made, 0, sizeof made);
    made.invoice = payment->invoice;
    made.reference = payment->reference;
    made.person = payment->person;
    made.note_len = (uint16_t)payment->note.length;
    made.paid_by = payment->paid_by;
    invoices_model_put(output, INVOICES_PAYMENT_SET, &made, sizeof made);
    invoices_model_put_text(output, payment->note);
}

static void model_list_answer(const model_run *run, invoices_answered_list *answer, uint8_t problem, uint32_t reference) {
    if (problem == MODEL_SAME) answer->result = INVOICES_RESULT_UNCHANGED;
    if (problem == MODEL_VALID || problem == MODEL_SAME) return;
    model_reject(run->output, answer->invoice, reference, run->request->kind == INVOICES_MARK_NOT_INVOICE ? COMMAND_MARK
                                                                                                         : COMMAND_PAYMENT);
    model_reason(run->output, problem);
    answer->outcome = INVOICES_OUTCOME_REFUSED;
    answer->result = INVOICES_RESULT_NONE;
    answer->refusal = problem;
}

static invoices_answered_list model_answer_of(const call_request *call, uint32_t invoice) {
    invoices_answered_list answer;
    memset(&answer, 0, sizeof answer);
    answer.call = *call;
    answer.invoice = invoice;
    answer.outcome = INVOICES_OUTCOME_DONE;
    answer.result = INVOICES_RESULT_DONE;
    return answer;
}

static void model_finish(const model_run *run, invoices_answered_list *answer, uint8_t problem, uint32_t reference) {
    uint32_t invoice = answer->invoice;
    model_list_answer(run, answer, problem, reference);
    answer->invoice = model_clamp(invoice, 8192);
    invoices_model_put(run->output, INVOICES_ANSWERED_LIST, answer, sizeof *answer);
}

void model_link(const model_run *run) {
    invoices_link_payment link;
    invoices_answered_list answer;
    model_payment payment;
    uint8_t problem = INVOICES_REJECT_BAD_FIELD;
    memcpy(&link, run->request->bytes, sizeof link);
    if (!model_call_ok(&link.call)) return;
    payment = (model_payment){.invoice = link.invoice, .reference = link.entry, .person = link.call.ticket.person,
                              .paid_by = link.paid_by, .note = model_tail(run->request, sizeof link, 0, 0)};
    if (model_zero(link.reserved, 5) && link.note_len <= 160 && (link.paid_by == 2 || link.paid_by == 3) &&
        model_tail_is(run->request, sizeof link, link.note_len)) {
        payment.note.length = link.note_len;
        problem = model_payment_problem(run->world, &payment, run->seconds);
    }
    if (problem == MODEL_VALID) model_payment_fact(run->output, &payment);
    answer = model_answer_of(&link.call, link.invoice);
    answer.entry = link.paid_by == 2 ? model_clamp(link.entry, 6144) : 0;
    model_finish(run, &answer, problem, link.entry);
}

static void model_unlink_answer(const model_world *world, invoices_answered_list *answer, const money_invoices_record *record) {
    answer->pay_before = invoices_model_pay_state(world, record);
    answer->entry = record->paid_by == 2 ? model_clamp(record->paid_ref, 6144) : 0;
    answer->request = record->paid_by == 1 ? record->paid_ref : 0;
}

void model_unlink(const model_run *run) {
    invoices_unlink_payment unlink;
    invoices_answered_list answer;
    model_payment payment;
    uint8_t problem = INVOICES_REJECT_BAD_FIELD;
    memcpy(&unlink, run->request->bytes, sizeof unlink);
    if (!model_call_ok(&unlink.call)) return;
    payment = (model_payment){.invoice = unlink.invoice, .person = unlink.call.ticket.person,
                              .note = model_tail(run->request, sizeof unlink, 0, 0)};
    if (unlink.reserved == 0 && model_tail_is(run->request, sizeof unlink, 0)) {
        problem = model_payment_problem(run->world, &payment, run->seconds);
    }
    answer = model_answer_of(&unlink.call, unlink.invoice);
    if (problem == MODEL_VALID) {
        model_unlink_answer(run->world, &answer, model_record(run->world->invoices, unlink.invoice));
        model_payment_fact(run->output, &payment);
    }
    model_finish(run, &answer, problem, 0);
}

void model_set(const model_run *run) {
    invoices_set_payment set;
    model_payment payment;
    uint8_t problem = INVOICES_REJECT_BAD_FIELD;
    memcpy(&set, run->request->bytes, sizeof set);
    payment = (model_payment){.invoice = set.invoice, .reference = set.reference, .person = set.person,
                              .paid_by = set.paid_by, .note = model_tail(run->request, sizeof set, 0, 0)};
    if (set.reserved == 0 && set.note_len <= 160 && model_tail_is(run->request, sizeof set, set.note_len)) {
        payment.note.length = set.note_len;
        problem = model_payment_problem(run->world, &payment, run->seconds);
    }
    if (problem == MODEL_VALID) model_payment_fact(run->output, &payment);
    if (problem == MODEL_VALID || problem == MODEL_SAME) return;
    model_reject(run->output, set.invoice, set.reference, COMMAND_PAYMENT);
    model_reason(run->output, problem);
}

static bool model_mark_shape(const invoices_mark_not_invoice *mark, model_text note, int64_t seconds) {
    bool shape = mark->call.ticket.person != 0 && seconds > 0 && mark->reserved[0] == 0 && mark->reserved[1] == 0;
    return shape && note.length >= 1 && note.length <= 160 && model_text_ok(note);
}

static uint8_t model_mark_problem(const model_run *run, const invoices_mark_not_invoice *mark, model_text note) {
    const money_invoices_record *record = model_record(run->world->invoices, mark->invoice);
    if (!model_mark_shape(mark, note, run->seconds)) return INVOICES_REJECT_BAD_FIELD;
    if (record == NULL) return INVOICES_REJECT_UNKNOWN;
    if (record->verdict == 2) return INVOICES_REJECT_ALREADY_MARKED;
    if (record->paid_by != 0) return INVOICES_REJECT_LINKED;
    if (model_free(run->world->invoices) < model_need(run->world->invoices, mark->invoice, SLOT_PERSON_NOTE, note.length)) {
        return INVOICES_REJECT_TEXTS_FULL;
    }
    return MODEL_VALID;
}

static void model_mark_made(const model_run *run, const invoices_mark_not_invoice *mark, model_text note) {
    invoices_marked made;
    memset(&made, 0, sizeof made);
    made.invoice = mark->invoice;
    made.person = mark->call.ticket.person;
    made.note_len = mark->note_len;
    invoices_model_put(run->output, INVOICES_MARKED, &made, sizeof made);
    invoices_model_put_text(run->output, note);
}

void invoices_model_mark(const model_run *run) {
    invoices_mark_not_invoice mark;
    invoices_answered_list answer;
    model_text note;
    uint8_t problem = INVOICES_REJECT_BAD_FIELD;
    memcpy(&mark, run->request->bytes, sizeof mark);
    if (!model_call_ok(&mark.call)) return;
    note = model_tail(run->request, sizeof mark, 0, mark.note_len);
    if (mark.note_len <= 160 && model_tail_is(run->request, sizeof mark, mark.note_len)) problem = model_mark_problem(run, &mark, note);
    if (problem == MODEL_VALID) model_mark_made(run, &mark, note);
    answer = model_answer_of(&mark.call, mark.invoice);
    model_finish(run, &answer, problem, 0);
}
