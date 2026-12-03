#include <stdint.h>
#include <string.h>

#include "lib/view/argcode/argcode.h"
#include "systems/money/bank/payreq/src/payreq_inner.h"

static bool fields_valid(const bank_payreq_request *event, uint32_t tail_bytes) {
    if (event->call.ticket.person == 0 || event->reason_len < 1 || event->reason_len > BANK_REASON_MAX) return false;
    if (tail_bytes != event->reason_len || event->invoice_count > BANK_INVOICES_MAX) return false;
    return payreq_zero(event->reserved, sizeof event->reserved);
}

static bool iban_valid(const bank_payreq_request *event) {
    core_str_t iban = {event->iban, event->iban_len};
    if (event->iban_len < BANK_IBAN_MIN || event->iban_len > BANK_IBAN_MAX) return false;
    if (!payreq_zero(event->iban + event->iban_len, (size_t)(BANK_IBAN_MAX - event->iban_len))) return false;
    return argcode_iban_valid(iban);
}

static bool dates_valid(const bank_payreq_request *event, const ev_head *head) {
    int64_t now_s = 0;
    if (!payreq_now_s(head, &now_s) || !payreq_day_in_range(event->due_day)) return false;
    return event->due_day >= payreq_local_day(now_s);
}

uint8_t payreq_request_problem(const bank_payreq_request *event, uint32_t tail_bytes, const ev_head *head) {
    if (!fields_valid(event, tail_bytes)) return BANK_PAYREQ_REJECT_BAD_FIELD;
    if (!iban_valid(event)) return BANK_PAYREQ_REJECT_BAD_IBAN;
    if (event->amount_cents < 1 || event->amount_cents > BANK_REQUEST_MAX_CENTS) return BANK_PAYREQ_REJECT_BAD_AMOUNT;
    if (!dates_valid(event, head)) return BANK_PAYREQ_REJECT_BAD_DATE;
    return PAYREQ_VALID;
}

static uint8_t room_problem(const money_bank_bank *bank, uint16_t reason_len) {
    if (money_bank_requests_full(bank)) return BANK_PAYREQ_REJECT_FULL;
    if (money_bank_reason_room(bank) < reason_len) return BANK_PAYREQ_REJECT_FULL;
    return PAYREQ_VALID;
}

static bank_payreq_added added_of(const bank_payreq_request *event, uint32_t request) {
    bank_payreq_added added;
    memset(&added, 0, sizeof added);
    added.request = request;
    added.requested_by = event->call.ticket.person;
    added.amount_cents = event->amount_cents;
    added.due_day = event->due_day;
    added.reason_len = event->reason_len;
    added.iban_len = event->iban_len;
    memcpy(added.iban, event->iban, sizeof added.iban);
    return added;
}

static void echo_request(bank_answered_requests *answered, const bank_payreq_request *event, uint32_t request) {
    answered->request = request;
    answered->amount_cents = event->amount_cents;
    answered->due_day = event->due_day;
    answered->invoice_count = event->invoice_count;
    answered->iban_len = event->iban_len;
    memcpy(answered->iban, event->iban, sizeof answered->iban);
    memcpy(answered->invoices, event->invoices, sizeof(uint32_t) * event->invoice_count);
}

static void add(const ev_view *view, const bank_payreq_request *event, const unsigned char *reason, ev_out *out) {
    payreq_books books = {payreq_read_bank(view), payreq_read_invoices(view), payreq_read_ledger(view)};
    bank_answered_requests answered = payreq_answer_of(&event->call, BANK_OUTCOME_DONE);
    bank_payreq_added added = added_of(event, money_bank_request_count(books.bank) + 1u);
    unsigned char *tail = payreq_emit_added(out, &added, event->reason_len);
    if (tail == NULL) return;
    memcpy(tail, reason, event->reason_len);
    ev_commit(out);
    echo_request(&answered, event, added.request);
    if (!payreq_link(out, &books, event, &answered)) return;
    payreq_answer(out, &answered, reason, event->reason_len);
}

void payreq_on_request(const ev_view *view, const ev_head *head, const bank_payreq_request *event, ev_out *out) {
    const money_bank_bank *bank = payreq_read_bank(view);
    payreq_refusal refusal = {.request = 0, .command = BANK_PAYREQ_COMMAND_REQUEST, .reason = PAYREQ_VALID};
    uint32_t tail_bytes = 0;
    const unsigned char *reason = ev_view_tail(view, &tail_bytes);
    if (!payreq_call_holds(&event->call)) return;
    if (bank == NULL) {
        payreq_broken(out, &event->call);
        return;
    }
    refusal.reason = payreq_request_problem(event, reason == NULL ? 0u : tail_bytes, head);
    if (refusal.reason == PAYREQ_VALID) refusal.reason = room_problem(bank, event->reason_len);
    if (refusal.reason != PAYREQ_VALID) {
        payreq_refuse_call(out, &event->call, refusal);
        return;
    }
    add(view, event, reason, out);
}
