#include <stdint.h>
#include <string.h>

#include "systems/money/bank/payreq/src/payreq_inner.h"

static uint8_t standing_problem(const money_bank_bank *bank, uint32_t request) {
    const money_bank_request *record = money_bank_request_of(bank, request);
    if (record == NULL) return BANK_PAYREQ_REJECT_UNKNOWN;
    if (record->status != MONEY_BANK_REQUESTED) return BANK_PAYREQ_REJECT_NOT_REQUESTED;
    return PAYREQ_VALID;
}

static uint8_t paid_problem(const money_bank_bank *bank, const ev_head *head, const bank_payreq_mark_paid *event) {
    int64_t now_s = 0;
    uint8_t problem = BANK_PAYREQ_REJECT_BAD_FIELD;
    if (event->call.ticket.person != 0) problem = standing_problem(bank, event->request);
    if (problem != PAYREQ_VALID) return problem;
    if (!payreq_now_s(head, &now_s) || !payreq_day_in_range(event->paid_day)) return BANK_PAYREQ_REJECT_BAD_DATE;
    return event->paid_day <= payreq_local_day(now_s) ? PAYREQ_VALID : BANK_PAYREQ_REJECT_BAD_DATE;
}

static uint8_t cancel_problem(const money_bank_bank *bank, const ev_head *head, const bank_payreq_cancel *event) {
    int64_t now_s = 0;
    uint8_t problem = BANK_PAYREQ_REJECT_BAD_FIELD;
    if (event->call.ticket.person != 0 && event->reserved == 0) problem = standing_problem(bank, event->request);
    if (problem != PAYREQ_VALID) return problem;
    return payreq_now_s(head, &now_s) ? PAYREQ_VALID : BANK_PAYREQ_REJECT_BAD_DATE;
}

static bank_payreq_payment_marked marked_of(const bank_payreq_mark_paid *event) {
    bank_payreq_payment_marked marked;
    memset(&marked, 0, sizeof marked);
    marked.request = event->request;
    marked.marked_by = event->call.ticket.person;
    marked.paid_day = event->paid_day;
    marked.paid_by = BANK_PAID_BY_PERSON;
    return marked;
}

void payreq_on_mark_paid(const ev_view *view, const ev_head *head, const bank_payreq_mark_paid *event, ev_out *out) {
    const money_bank_bank *bank = payreq_read_bank(view);
    bank_answered_requests answered = payreq_answer_of(&event->call, BANK_OUTCOME_DONE);
    payreq_refusal refusal = {.request = event->request, .command = BANK_PAYREQ_COMMAND_MARK_PAID, .reason = 0};
    bank_payreq_payment_marked marked = marked_of(event);
    if (!payreq_call_holds(&event->call)) return;
    if (bank == NULL) {
        payreq_broken(out, &event->call);
        return;
    }
    answered.request = payreq_echo_request(event->request);
    answered.paid_day = payreq_echo_day(event->paid_day);
    refusal.reason = paid_problem(bank, head, event);
    if (refusal.reason != PAYREQ_VALID) {
        payreq_refuse(out, &answered, refusal);
        return;
    }
    if (payreq_emit_payment_marked(out, &marked)) payreq_answer(out, &answered, NULL, 0);
}

void payreq_on_cancel(const ev_view *view, const ev_head *head, const bank_payreq_cancel *event, ev_out *out) {
    const money_bank_bank *bank = payreq_read_bank(view);
    bank_answered_requests answered = payreq_answer_of(&event->call, BANK_OUTCOME_DONE);
    payreq_refusal refusal = {.request = event->request, .command = BANK_PAYREQ_COMMAND_CANCEL, .reason = 0};
    bank_payreq_cancel_recorded cancelled = {.request = event->request, .cancelled_by = event->call.ticket.person};
    if (!payreq_call_holds(&event->call)) return;
    if (bank == NULL) {
        payreq_broken(out, &event->call);
        return;
    }
    answered.request = payreq_echo_request(event->request);
    refusal.reason = cancel_problem(bank, head, event);
    if (refusal.reason != PAYREQ_VALID) {
        payreq_refuse(out, &answered, refusal);
        return;
    }
    if (payreq_emit_cancel_recorded(out, &cancelled)) payreq_answer(out, &answered, NULL, 0);
}
