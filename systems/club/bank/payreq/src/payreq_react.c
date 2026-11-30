#include <string.h>

#include "systems/club/bank/payreq/src/payreq_internal.h"

void payreq_append(rx_emit_t *out, const ev_t *input, ev_t *event) {
    event->h.corr = input->h.corr;
    event->h.mono_ms = input->h.mono_ms;
    if (out->ev != NULL && out->n < out->cap) {
        out->ev[out->n++] = *event;
    } else if (out->n <= out->cap && out->cap < UINT8_MAX) {
        out->n = (uint8_t)(out->cap + 1u);
    }
}

void payreq_emit(rx_emit_t *out, const ev_t *input, uint16_t type, const void *payload, size_t bytes) {
    ev_t fact;
    if (!ev_put(&fact, payreq_row(type), payload, bytes)) return;
    payreq_append(out, input, &fact);
}

void payreq_refuse(rx_emit_t *out, const ev_t *command, uint32_t request, uint8_t reason) {
    payreq_rejected_t rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.request = request;
    rejected.command = command->h.type;
    rejected.reason = reason;
    payreq_emit(out, command, PAYREQ_REJECTED, &rejected, sizeof rejected);
}

static uint8_t standing_problem(const payreq_slice_t *slice, uint32_t request) {
    const payreq_record_t *record = payreq_get(slice, request);
    if (record == NULL) return PAYREQ_REJECT_UNKNOWN;
    if (record->status != PAYREQ_REQUESTED) return PAYREQ_REJECT_NOT_REQUESTED;
    return PAYREQ_VALID;
}

static void react_request(const payreq_slice_t *slice, const ev_t *command, rx_emit_t *out) {
    payreq_request_t request;
    uint8_t problem;
    if (!ev_get(command, payreq_row(PAYREQ_REQUEST), &request, sizeof request)) return;
    problem = payreq_request_problem(&request);
    if (problem == PAYREQ_VALID && payreq_full(slice)) problem = PAYREQ_REJECT_FULL;
    if (problem != PAYREQ_VALID) {
        payreq_refuse(out, command, 0, problem);
        return;
    }
    request.request = slice->n_requests + 1u;
    payreq_emit(out, command, PAYREQ_ADDED, &request, sizeof request);
}

static uint8_t paid_problem(const payreq_slice_t *slice, const payreq_paid_t *paid) {
    uint8_t problem = payreq_paid_fields_problem(paid);
    if (problem == PAYREQ_VALID) problem = standing_problem(slice, paid->request);
    if (problem == PAYREQ_VALID && !payreq_paid_date_ok(paid)) problem = PAYREQ_REJECT_BAD_DATE;
    return problem;
}

static void react_paid(const payreq_slice_t *slice, const ev_t *command, rx_emit_t *out) {
    payreq_paid_t paid;
    uint8_t problem;
    if (!ev_get(command, payreq_row(PAYREQ_MARK_PAID), &paid, sizeof paid)) return;
    problem = paid_problem(slice, &paid);
    if (problem != PAYREQ_VALID) {
        payreq_refuse(out, command, paid.request, problem);
        return;
    }
    payreq_emit(out, command, PAYREQ_PAYMENT_MARKED, &paid, sizeof paid);
}

static uint8_t cancel_problem(const payreq_slice_t *slice, const payreq_cancel_t *cancel) {
    uint8_t problem = cancel->cancelled_by == 0 ? PAYREQ_REJECT_BAD_FIELD : PAYREQ_VALID;
    if (problem == PAYREQ_VALID) problem = standing_problem(slice, cancel->request);
    if (problem == PAYREQ_VALID && cancel->cancelled_utc <= 0) problem = PAYREQ_REJECT_BAD_DATE;
    return problem;
}

static void react_cancel(const payreq_slice_t *slice, const ev_t *command, rx_emit_t *out) {
    payreq_cancel_t cancel;
    uint8_t problem;
    if (!ev_get(command, payreq_row(PAYREQ_CANCEL), &cancel, sizeof cancel)) return;
    problem = cancel_problem(slice, &cancel);
    if (problem != PAYREQ_VALID) {
        payreq_refuse(out, command, cancel.request, problem);
        return;
    }
    payreq_emit(out, command, PAYREQ_CANCEL_RECORDED, &cancel, sizeof cancel);
}

void payreq_react(const void *const *slices, const ev_t *event, rx_emit_t *out) {
    if (slices == NULL || slices[0] == NULL || slices[1] == NULL || event == NULL || out == NULL) return;
    switch (event->h.type) {
    case PAYREQ_REQUEST: react_request(slices[0], event, out); break;
    case PAYREQ_PUT_REASON: payreq_react_reason(slices[0], slices[1], event, out); break;
    case PAYREQ_MARK_PAID: react_paid(slices[0], event, out); break;
    case PAYREQ_CANCEL: react_cancel(slices[0], event, out); break;
    default: break;
    }
}
