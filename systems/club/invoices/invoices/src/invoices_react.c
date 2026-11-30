#include <string.h>

#include "systems/club/invoices/invoices/src/invoices_internal.h"

static bool file_fields_ok(const invoices_file_t *file) {
    if (file->invoice != 0 || file->size == 0 || file->seen_utc <= 0 || file->modified_utc < 0) return false;
    if (file->mime < INVOICES_MIME_PDF || file->mime > INVOICES_MIME_OTHER || file->path_len == 0) return false;
    if (file->drive_id_len == 0 || file->drive_id_len > INVOICES_DRIVE_ID_MAX) return false;
    if (!invoices_zero(file->reserved, sizeof file->reserved)) return false;
    return !invoices_zero(file->checksum, sizeof file->checksum);
}

static uint8_t file_problem(const invoices_view_t *view, const invoices_file_t *file) {
    if (!file_fields_ok(file)) return INVOICES_REJECT_BAD_FIELD;
    if (invoices_by_checksum(view->slice, file->checksum) != 0) return INVOICES_NOTHING;
    if (view->slice->n_records >= INVOICES_CAP) return INVOICES_REJECT_FULL;
    if (invoices_pool_free(view->texts) < (uint32_t)file->path_len + file->drive_id_len) {
        return INVOICES_REJECT_TEXTS_FULL;
    }
    return INVOICES_VALID;
}

static void react_file(const invoices_view_t *view, const ev_t *command, rx_emit_t *out) {
    invoices_file_t file;
    uint8_t problem;
    if (!ev_get(command, invoices_row(INVOICES_ADD_FILE), &file, sizeof file)) return;
    problem = file_problem(view, &file);
    if (problem == INVOICES_NOTHING) return;
    if (problem != INVOICES_VALID) {
        invoices_refuse_invoice(out, command, file.invoice, problem);
        return;
    }
    file.invoice = view->slice->n_records + 1u;
    invoices_emit(out, command, INVOICES_FILE_ADDED, &file, sizeof file);
}

static bool mark_fields_ok(const invoices_mark_t *mark) {
    if (mark->verdict != INVOICES_VERDICT_NOT_INVOICE || mark->person == 0 || mark->decided_utc <= 0) return false;
    if (mark->note_len == 0 || mark->note_len > INVOICES_NOTE_MAX) return false;
    return invoices_zero(mark->reserved, sizeof mark->reserved);
}

static uint8_t mark_problem(const invoices_view_t *view, const invoices_mark_t *mark) {
    const invoices_record_t *record;
    if (!mark_fields_ok(mark)) return INVOICES_REJECT_BAD_FIELD;
    record = invoices_record(view->slice, mark->invoice);
    if (record == NULL) return INVOICES_REJECT_UNKNOWN;
    if (record->verdict == INVOICES_VERDICT_NOT_INVOICE) return INVOICES_REJECT_ALREADY_MARKED;
    if (record->paid_by != INVOICES_PAID_BY_NONE) return INVOICES_REJECT_LINKED;
    if (invoices_pool_free(view->texts) < mark->note_len) return INVOICES_REJECT_TEXTS_FULL;
    return INVOICES_VALID;
}

static void react_mark(const invoices_view_t *view, const ev_t *command, rx_emit_t *out) {
    invoices_mark_t mark;
    uint8_t problem;
    if (!ev_get(command, invoices_row(INVOICES_MARK), &mark, sizeof mark)) return;
    problem = mark_problem(view, &mark);
    if (problem != INVOICES_VALID) {
        invoices_refuse_invoice(out, command, mark.invoice, problem);
        return;
    }
    invoices_emit(out, command, INVOICES_MARKED, &mark, sizeof mark);
}

void invoices_react(const void *const *slices, const ev_t *event, rx_emit_t *out) {
    invoices_view_t view;
    if (slices == NULL || event == NULL || out == NULL || !invoices_view_bind(&view, slices)) return;
    switch (event->h.type) {
    case INVOICES_ADD_FILE: react_file(&view, event, out); break;
    case INVOICES_PUT_READING: invoices_react_reading(&view, event, out); break;
    case INVOICES_CORRECT: invoices_react_correct(&view, event, out); break;
    case INVOICES_PUT_TEXT: invoices_react_text(&view, event, out); break;
    case INVOICES_MARK: react_mark(&view, event, out); break;
    case INVOICES_SET_PAYMENT: invoices_react_payment(&view, event, out); break;
    default: break;
    }
}
