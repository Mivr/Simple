#include <string.h>

#include "systems/club/books/monthend/src/monthend_internal.h"

static void append(rx_emit_t *out, const ev_t *input, ev_t *event) {
    event->h.corr = input->h.corr;
    event->h.mono_ms = input->h.mono_ms;
    if (out->ev != NULL && out->n < out->cap) {
        out->ev[out->n++] = *event;
    } else if (out->n <= out->cap && out->cap < UINT8_MAX) {
        out->n = (uint8_t)(out->cap + 1u);
    }
}

void monthend_emit(rx_emit_t *out, const ev_t *input, uint16_t type, const void *payload, size_t bytes) {
    ev_t fact;
    if (!ev_put(&fact, monthend_row(type), payload, bytes)) return;
    append(out, input, &fact);
}

void monthend_refuse(rx_emit_t *out, const ev_t *command, int32_t month_day, uint8_t reason, uint8_t item) {
    monthend_rejected_t rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.month_day = month_day;
    rejected.command = command->h.type;
    rejected.reason = reason;
    rejected.item = item;
    monthend_emit(out, command, MONTHEND_REJECTED, &rejected, sizeof rejected);
}

static uint8_t close_problem(const monthend_slice_t *slice, const monthend_close_t *closing) {
    uint8_t problem = monthend_close_problem(closing);
    const monthend_month_t *month = monthend_month(slice, closing->month_day);
    if (problem != MONTHEND_VALID) return problem;
    if (month != NULL && month->state == MONTHEND_STATE_CLOSED) return MONTHEND_REJECT_ALREADY;
    if (!monthend_close_in_time(closing)) return MONTHEND_REJECT_TOO_EARLY;
    if (month == NULL && monthend_months_used(slice) >= MONTHEND_MONTHS_CAP) return MONTHEND_REJECT_FULL;
    return MONTHEND_VALID;
}

static void react_close(const monthend_slice_t *slice, const ev_t *command, rx_emit_t *out) {
    monthend_close_t closing;
    uint8_t problem;
    if (!ev_get(command, monthend_row(MONTHEND_CLOSE), &closing, sizeof closing)) return;
    problem = close_problem(slice, &closing);
    if (problem != MONTHEND_VALID) {
        monthend_refuse(out, command, closing.month_day, problem, 0);
        return;
    }
    monthend_emit(out, command, MONTHEND_CLOSED, &closing, sizeof closing);
}

static void react_reopen(const monthend_slice_t *slice, const ev_t *command, rx_emit_t *out) {
    monthend_reopen_t reopen;
    uint8_t problem;
    if (!ev_get(command, monthend_row(MONTHEND_REOPEN), &reopen, sizeof reopen)) return;
    problem = monthend_reopen_problem(&reopen);
    if (problem == MONTHEND_VALID && !monthend_month_closed(slice, reopen.month_day)) {
        problem = MONTHEND_REJECT_NOT_CLOSED;
    }
    if (problem != MONTHEND_VALID) {
        monthend_refuse(out, command, reopen.month_day, problem, 0);
        return;
    }
    monthend_emit(out, command, MONTHEND_REOPENED, &reopen, sizeof reopen);
}

static bool class_known(const monthend_slice_t *slice, const monthend_class_t *entry) {
    uint32_t position = monthend_class_at(slice, entry->eik);
    if (position >= monthend_classes_used(slice)) return false;
    return memcmp(slice->classes[position].eik, entry->eik, MONTHEND_EIK_BYTES) == 0;
}

static void react_class(const monthend_slice_t *slice, const ev_t *command, rx_emit_t *out) {
    monthend_class_t entry;
    core_str_t eik;
    if (!ev_get(command, monthend_row(MONTHEND_PUT_CLASS), &entry, sizeof entry)) return;
    if (!monthend_class_ok(&entry)) {
        monthend_refuse(out, command, 0, MONTHEND_REJECT_BAD_FIELD, 0);
        return;
    }
    eik.ptr = entry.eik;
    eik.len = monthend_text_len(entry.eik, sizeof entry.eik);
    if (monthend_class(slice, eik) == entry.class) return;
    if (!class_known(slice, &entry) && monthend_classes_used(slice) >= MONTHEND_CLASSES_CAP) {
        monthend_refuse(out, command, 0, MONTHEND_REJECT_FULL, 0);
        return;
    }
    monthend_emit(out, command, MONTHEND_CLASS_SET, &entry, sizeof entry);
}

void monthend_react(const void *const *slices, const ev_t *event, rx_emit_t *out) {
    if (slices == NULL || slices[0] == NULL || event == NULL || out == NULL) return;
    switch (event->h.type) {
    case MONTHEND_MARK: monthend_react_mark(slices[0], event, out); break;
    case MONTHEND_CLOSE: react_close(slices[0], event, out); break;
    case MONTHEND_REOPEN: react_reopen(slices[0], event, out); break;
    case MONTHEND_PUT_CLASS: react_class(slices[0], event, out); break;
    default: break;
    }
}
