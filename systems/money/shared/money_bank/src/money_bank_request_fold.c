#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/shared/money_bank/src/money_bank_glue.h"
#include "systems/money/shared/money_bank/src/money_bank_part.h"

static int64_t head_seconds(const ev_head *head) {
    return head->time_us == INT64_MIN ? 0 : head->time_us / MONEY_BANK_MICROSECONDS;
}

static bool same_request(const money_bank_request *record, const bank_payreq_added *event) {
    return record->requested_by == event->requested_by && record->amount_cents == event->amount_cents &&
           record->due_day == event->due_day && record->iban_len == event->iban_len &&
           memcmp(record->iban, event->iban, sizeof record->iban) == 0;
}

static void write_request(money_bank_request *record, const ev_head *head, const bank_payreq_added *event) {
    memset(record, 0, sizeof *record);
    record->request = event->request;
    record->requested_by = event->requested_by;
    record->requested_utc = head_seconds(head);
    record->amount_cents = event->amount_cents;
    record->due_day = event->due_day;
    record->status = MONEY_BANK_REQUESTED;
    record->iban_len = event->iban_len;
    memcpy(record->iban, event->iban, sizeof record->iban);
}

static void add_request(money_bank_bank *state, const ev_head *head, const bank_payreq_added *event, ev_bytes tail) {
    money_bank_request *record = &state->request[event->request - 1u];
    write_request(record, head, event);
    record->text_missing = event->text_missing;
    if (event->reason_len != 0 && !money_bank_reason_store(state, record, tail.bytes, event->reason_len)) {
        record->text_missing = 1;
        money_bank_count(&state->n_reason_refused);
    }
    state->n_requests = event->request;
}

static void repeat_request(money_bank_bank *state, const money_bank_request *record, const bank_payreq_added *event,
                           ev_bytes tail) {
    if (!money_bank_reason_equal(state, record, tail.bytes, event->reason_len)) money_bank_count(&state->n_reason_refused);
}

void money_bank_bank_on_added(money_bank_bank *state, const ev_head *head, const bank_payreq_added *event, ev_bytes tail) {
    const money_bank_request *known;
    if (!money_bank_added_valid(event, tail.len)) {
        money_bank_count(&state->n_request_rejected);
        return;
    }
    known = money_bank_request_slot(state, event->request);
    if (known != NULL && same_request(known, event)) {
        repeat_request(state, known, event, tail);
        return;
    }
    if (event->request != money_bank_requests_used(state) + 1u) {
        money_bank_count(&state->n_request_rejected);
        return;
    }
    add_request(state, head, event, tail);
}

static bool same_payment(const money_bank_request *record, const bank_payreq_payment_marked *event) {
    return record->status == MONEY_BANK_PAID && record->paid_day == event->paid_day && record->paid_by == event->paid_by &&
           record->closed_by == event->marked_by && memcmp(record->txn, event->txn, sizeof record->txn) == 0;
}

void money_bank_bank_on_payment_marked(money_bank_bank *state, const ev_head *head,
                                       const bank_payreq_payment_marked *event) {
    money_bank_request *record;
    if (!money_bank_payment_valid(event)) {
        money_bank_count(&state->n_request_rejected);
        return;
    }
    record = money_bank_request_slot(state, event->request);
    if (record != NULL && same_payment(record, event)) return;
    if (record == NULL || record->status != MONEY_BANK_REQUESTED) {
        money_bank_count(&state->n_request_rejected);
        return;
    }
    record->status = MONEY_BANK_PAID;
    record->paid_day = event->paid_day;
    record->paid_by = event->paid_by;
    record->closed_by = event->marked_by;
    record->closed_utc = head_seconds(head);
    memcpy(record->txn, event->txn, sizeof record->txn);
}

void money_bank_bank_on_cancel_recorded(money_bank_bank *state, const ev_head *head,
                                        const bank_payreq_cancel_recorded *event) {
    money_bank_request *record = money_bank_request_slot(state, event->request);
    if (event->cancelled_by == 0) {
        money_bank_count(&state->n_request_rejected);
        return;
    }
    if (record != NULL && record->status == MONEY_BANK_CANCELLED && record->closed_by == event->cancelled_by) return;
    if (record == NULL || record->status != MONEY_BANK_REQUESTED) {
        money_bank_count(&state->n_request_rejected);
        return;
    }
    record->status = MONEY_BANK_CANCELLED;
    record->closed_by = event->cancelled_by;
    record->closed_utc = head_seconds(head);
}

void money_bank_bank_on_payreq_rejected(money_bank_bank *state, const ev_head *head, const bank_payreq_rejected *event) {
    (void)head;
    (void)event;
    money_bank_count(&state->n_request_rejected);
}
