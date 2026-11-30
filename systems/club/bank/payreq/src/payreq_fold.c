#include <string.h>

#include "systems/club/bank/payreq/src/payreq_internal.h"

static void count_rejected(payreq_slice_t *slice) {
    if (slice->n_rejected < UINT32_MAX) slice->n_rejected++;
}

static payreq_record_t *record_at(payreq_slice_t *slice, uint32_t request) {
    if (request == 0 || request > payreq_used(slice)) return NULL;
    return &slice->records[request - 1u];
}

static bool added_ok(const payreq_request_t *request) {
    payreq_request_t unnumbered = *request;
    unnumbered.request = 0;
    return request->request != 0 && payreq_request_problem(&unnumbered) == PAYREQ_VALID;
}

static bool same_request(const payreq_record_t *record, const payreq_request_t *request) {
    return record->requested_by == request->requested_by && record->requested_utc == request->requested_utc &&
           record->amount_cents == request->amount_cents && record->due_day == request->due_day &&
           record->iban_len == request->iban_len && memcmp(record->iban, request->iban, sizeof record->iban) == 0;
}

static void write_request(payreq_record_t *record, const payreq_request_t *request) {
    memset(record, 0, sizeof *record);
    record->request = request->request;
    record->requested_by = request->requested_by;
    record->requested_utc = request->requested_utc;
    record->amount_cents = request->amount_cents;
    record->due_day = request->due_day;
    record->status = PAYREQ_REQUESTED;
    record->iban_len = request->iban_len;
    memcpy(record->iban, request->iban, sizeof record->iban);
}

static void fold_added(payreq_slice_t *slice, const ev_t *event) {
    payreq_request_t request;
    const payreq_record_t *known;
    if (!ev_get(event, payreq_row(PAYREQ_ADDED), &request, sizeof request) || !added_ok(&request)) {
        count_rejected(slice);
        return;
    }
    known = record_at(slice, request.request);
    if (known != NULL && same_request(known, &request)) return;
    if (request.request != slice->n_requests + 1u || request.request > PAYREQ_CAP) {
        count_rejected(slice);
        return;
    }
    write_request(&slice->records[request.request - 1u], &request);
    slice->n_requests = request.request;
}

static bool same_payment(const payreq_record_t *record, const payreq_paid_t *paid) {
    return record->status == PAYREQ_PAID && record->paid_day == paid->paid_day && record->paid_by == paid->paid_by &&
           record->closed_by == paid->marked_by && record->closed_utc == paid->marked_utc &&
           memcmp(record->txn, paid->txn, sizeof record->txn) == 0;
}

static void fold_marked(payreq_slice_t *slice, const ev_t *event) {
    payreq_paid_t paid;
    payreq_record_t *record;
    if (!ev_get(event, payreq_row(PAYREQ_PAYMENT_MARKED), &paid, sizeof paid) ||
        payreq_paid_fields_problem(&paid) != PAYREQ_VALID) {
        count_rejected(slice);
        return;
    }
    record = record_at(slice, paid.request);
    if (record != NULL && same_payment(record, &paid)) return;
    if (record == NULL || record->status != PAYREQ_REQUESTED) {
        count_rejected(slice);
        return;
    }
    record->status = PAYREQ_PAID;
    record->paid_day = paid.paid_day;
    record->paid_by = paid.paid_by;
    record->closed_by = paid.marked_by;
    record->closed_utc = paid.marked_utc;
    memcpy(record->txn, paid.txn, sizeof record->txn);
}

static bool same_cancel(const payreq_record_t *record, const payreq_cancel_t *cancel) {
    return record->status == PAYREQ_CANCELLED && record->closed_by == cancel->cancelled_by &&
           record->closed_utc == cancel->cancelled_utc;
}

static void fold_cancelled(payreq_slice_t *slice, const ev_t *event) {
    payreq_cancel_t cancel;
    payreq_record_t *record;
    if (!ev_get(event, payreq_row(PAYREQ_CANCEL_RECORDED), &cancel, sizeof cancel) || cancel.cancelled_by == 0) {
        count_rejected(slice);
        return;
    }
    record = record_at(slice, cancel.request);
    if (record != NULL && same_cancel(record, &cancel)) return;
    if (record == NULL || record->status != PAYREQ_REQUESTED) {
        count_rejected(slice);
        return;
    }
    record->status = PAYREQ_CANCELLED;
    record->closed_by = cancel.cancelled_by;
    record->closed_utc = cancel.cancelled_utc;
}

void payreq_fold(void *slice, const ev_t *event) {
    if (slice == NULL || event == NULL) return;
    switch (event->h.type) {
    case PAYREQ_ADDED: fold_added(slice, event); break;
    case PAYREQ_PAYMENT_MARKED: fold_marked(slice, event); break;
    case PAYREQ_CANCEL_RECORDED: fold_cancelled(slice, event); break;
    case PAYREQ_REJECTED: count_rejected(slice); break;
    default: break;
    }
}
