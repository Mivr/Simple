#include "systems/club/bank/payreq/src/payreq_internal.h"

const payreq_record_t *payreq_get(const payreq_slice_t *payreq, uint32_t request) {
    if (payreq == NULL || request == 0 || request > payreq_used(payreq)) return NULL;
    return &payreq->records[request - 1u];
}

payreq_status_t payreq_status(const payreq_slice_t *slice, uint32_t request, int32_t *paid_day) {
    const payreq_record_t *record = payreq_get(slice, request);
    if (paid_day != NULL) *paid_day = 0;
    if (record == NULL) return PAYREQ_UNKNOWN;
    switch (record->status) {
    case PAYREQ_REQUESTED: return PAYREQ_REQUESTED;
    case PAYREQ_PAID:
        if (paid_day != NULL) *paid_day = record->paid_day;
        return PAYREQ_PAID;
    case PAYREQ_CANCELLED: return PAYREQ_CANCELLED;
    default: return PAYREQ_UNKNOWN;
    }
}

uint32_t payreq_count(const payreq_slice_t *payreq) {
    return payreq == NULL ? 0 : payreq_used(payreq);
}

bool payreq_full(const payreq_slice_t *payreq) {
    return payreq != NULL && payreq->n_requests >= PAYREQ_CAP;
}

size_t payreq_list(const payreq_slice_t *payreq, uint8_t status, size_t skip, const payreq_record_t **out, size_t cap,
                   size_t *matched) {
    size_t written = 0, found = 0;
    uint32_t request;
    if (matched != NULL) *matched = 0;
    if (payreq == NULL || out == NULL) return 0;
    for (request = payreq_used(payreq); request > 0; request--) {
        const payreq_record_t *record = &payreq->records[request - 1u];
        if (status != PAYREQ_UNKNOWN && record->status != status) continue;
        if (found >= skip && written < cap) out[written++] = record;
        found++;
    }
    if (matched != NULL) *matched = found;
    return written;
}

uint32_t payreq_next_overdue(const payreq_slice_t *payreq, int32_t today, uint32_t after) {
    uint32_t request;
    if (payreq == NULL || after >= payreq_used(payreq)) return 0;
    for (request = after + 1u; request <= payreq_used(payreq); request++) {
        const payreq_record_t *record = &payreq->records[request - 1u];
        if (record->status == PAYREQ_REQUESTED && record->due_day < today) return request;
    }
    return 0;
}
