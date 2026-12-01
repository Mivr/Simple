#include <string.h>

#include "systems/club/books/monthend/tests/mefx.h"

unsigned mefx_react(const monthend_slice_t *slice, const ev_t *command, ev_t *out) {
    const void *slices[1];
    rx_emit_t emit;
    slices[0] = slice;
    emit.ev = out;
    emit.n = 0;
    emit.cap = MEFX_FACTS_CAP;
    monthend_react(slices, command, &emit);
    return emit.n;
}

unsigned mefx_deliver(monthend_slice_t *slice, const ev_t *command, ev_t *out) {
    unsigned emitted = mefx_react(slice, command, out);
    if (emitted == 1) monthend_fold(slice, &out[0]);
    return emitted;
}

unsigned mefx_run(monthend_slice_t *slice, uint16_t type, const void *payload, size_t bytes, ev_t *out) {
    ev_t command = mefx_ev(type, payload, bytes);
    return mefx_deliver(slice, &command, out);
}

monthend_rejected_t mefx_rejected(const ev_t *event) {
    monthend_rejected_t rejected;
    size_t row;
    memset(&rejected, 0xFF, sizeof rejected);
    for (row = 0; row < monthend_n_types; row++) {
        if (monthend_types[row].id != MONTHEND_REJECTED) continue;
        if (!ev_get(event, &monthend_types[row], &rejected, sizeof rejected)) rejected.reason = 0xFF;
    }
    return rejected;
}

bool mefx_refused_with(unsigned emitted, const ev_t *out, uint8_t reason) {
    return emitted == 1 && out[0].h.type == MONTHEND_REJECTED && mefx_rejected(&out[0]).reason == reason;
}

bool mefx_emitted(unsigned emitted, const ev_t *out, uint16_t type) {
    return emitted == 1 && out[0].h.type == type;
}

static uint8_t outcome(monthend_slice_t *slice, uint16_t type, const void *payload, size_t bytes, uint16_t fact) {
    ev_t out[MEFX_FACTS_CAP];
    unsigned emitted = mefx_run(slice, type, payload, bytes, out);
    if (emitted == 0) return MEFX_NOTHING;
    if (emitted != 1) return MEFX_ODD;
    if (out[0].h.type == fact) return MEFX_ACCEPTED;
    if (out[0].h.type == MONTHEND_REJECTED) return mefx_rejected(&out[0]).reason;
    return MEFX_ODD;
}

uint8_t mefx_mark_outcome(monthend_slice_t *slice, const monthend_mark_t *mark) {
    return outcome(slice, MONTHEND_MARK, mark, sizeof *mark, MONTHEND_MARKED);
}

uint8_t mefx_close_outcome(monthend_slice_t *slice, const monthend_close_t *closing) {
    return outcome(slice, MONTHEND_CLOSE, closing, sizeof *closing, MONTHEND_CLOSED);
}

uint8_t mefx_reopen_outcome(monthend_slice_t *slice, const monthend_reopen_t *reopen) {
    return outcome(slice, MONTHEND_REOPEN, reopen, sizeof *reopen, MONTHEND_REOPENED);
}

uint8_t mefx_class_outcome(monthend_slice_t *slice, const monthend_class_t *entry) {
    return outcome(slice, MONTHEND_PUT_CLASS, entry, sizeof *entry, MONTHEND_CLASS_SET);
}

bool mefx_close_month(monthend_slice_t *slice, int32_t month_first) {
    monthend_close_t closing = mefx_close(month_first);
    return mefx_close_outcome(slice, &closing) == MEFX_ACCEPTED;
}
