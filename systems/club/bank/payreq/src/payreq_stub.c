#include "systems/club/bank/payreq/payreq.h"

void payreq_fold(void *slice, const ev_t *event) {
    (void)slice;
    (void)event;
}

void payreq_texts_fold(void *slice, const ev_t *event) {
    (void)slice;
    (void)event;
}

void payreq_react(const void *const *slices, const ev_t *event, rx_emit_t *out) {
    (void)slices;
    (void)event;
    (void)out;
}

void payreq_watch(const void *const *slices, const ev_t *event, rx_emit_t *out) {
    (void)slices;
    (void)event;
    (void)out;
}

payreq_status_t payreq_status(const payreq_slice_t *slice, uint32_t request, int32_t *paid_day) {
    (void)slice;
    (void)request;
    (void)paid_day;
    return PAYREQ_UNKNOWN;
}

const payreq_record_t *payreq_get(const payreq_slice_t *payreq, uint32_t request) {
    (void)payreq;
    (void)request;
    return NULL;
}

uint32_t payreq_count(const payreq_slice_t *payreq) {
    (void)payreq;
    return 0;
}

bool payreq_full(const payreq_slice_t *payreq) {
    (void)payreq;
    return false;
}

size_t payreq_list(const payreq_slice_t *payreq, uint8_t status, size_t skip, const payreq_record_t **out, size_t cap,
                   size_t *matched) {
    (void)payreq;
    (void)status;
    (void)skip;
    (void)out;
    (void)cap;
    if (matched != NULL) *matched = 0;
    return 0;
}

uint32_t payreq_next_overdue(const payreq_slice_t *payreq, int32_t today, uint32_t after) {
    (void)payreq;
    (void)today;
    (void)after;
    return 0;
}

core_str_t payreq_reason(const payreq_texts_t *texts, uint32_t request) {
    core_str_t empty = {0};
    (void)texts;
    (void)request;
    return empty;
}

bool payreq_reason_complete(const payreq_texts_t *texts, uint32_t request) {
    (void)texts;
    (void)request;
    return false;
}
