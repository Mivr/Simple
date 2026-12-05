#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/invoices/view_files/tests/view_files_model.h"

enum { MODEL_FILE = 0, MODEL_WAITING = 1, MODEL_READING = 2 };

bool fmodel_broken_text(fmodel_text *text) {
    fmodel_put(text, "the invoice list is not available.\n");
    return false;
}

static bool known_invoice(const fmodel_call *call) {
    return money_invoices_exists(call->world->invoices, call->answered->invoice);
}

static bool reason_ok(const invoices_answered_files *answered) {
    return answered->refusal >= 1 && answered->refusal <= 18;
}

static bool nothing_else(const invoices_answered_files *answered, bool with_paths) {
    if (answered->text_bytes != 0 || answered->offset != 0 || answered->include_unreadable != 0) return false;
    return with_paths || (answered->path_len == 0 && answered->drive_id_len == 0);
}

static bool done_holds(const fmodel_call *call) {
    const invoices_answered_files *answered = call->answered;
    if (answered->outcome != INVOICES_OUTCOME_DONE || !known_invoice(call)) return false;
    return answered->result == 1 || answered->result == 2;
}

static bool file_holds(const fmodel_call *call) {
    const invoices_answered_files *answered = call->answered;
    if (!nothing_else(answered, true) || answered->reading_state != 0) return false;
    if (answered->outcome == INVOICES_OUTCOME_REFUSED) return reason_ok(answered);
    if (!done_holds(call)) return false;
    if (answered->path_len < 1 || answered->drive_id_len < 1 || (answered->flags & ~3u) != 0) return false;
    return answered->result == 2 || answered->flags == 0;
}

static bool waiting_holds(const fmodel_call *call) {
    const invoices_answered_files *answered = call->answered;
    if (answered->outcome != INVOICES_OUTCOME_READ) return false;
    if (answered->text_bytes != 0 || answered->path_len != 0 || answered->drive_id_len != 0) return false;
    if (answered->invoice != 0 || answered->result != 0 || answered->refusal != 0) return false;
    return answered->reading_state == 0 && answered->flags == 0 && answered->include_unreadable <= 1;
}

static bool reading_holds(const fmodel_call *call) {
    const invoices_answered_files *answered = call->answered;
    if (!nothing_else(answered, false)) return false;
    if (answered->outcome == INVOICES_OUTCOME_REFUSED) {
        bool needs = answered->refusal == 5 || answered->refusal == 6;
        return reason_ok(answered) && (!needs || known_invoice(call));
    }
    if (!done_holds(call)) return false;
    if (answered->reading_state < 2 || answered->reading_state > 5) return false;
    return (answered->flags & ~5u) == 0;
}

static bool outcome_holds(const fmodel_call *call) {
    uint16_t tool = call->answered->call.ticket.tool;
    if (!call->bound) return false;
    if (tool == MODEL_FILE) return file_holds(call);
    return tool == MODEL_WAITING ? waiting_holds(call) : reading_holds(call);
}

static bool arguments_hold(const invoices_answered_files *answered) {
    return answered->outcome == INVOICES_OUTCOME_BAD_ARGUMENTS && answered->text_bytes > 0 && answered->text_bytes <= 4096 &&
           answered->path_len == 0 && answered->drive_id_len == 0;
}

bool fmodel_replies(const fmodel_call *call) {
    return call->answered->call.ticket.tool <= MODEL_READING;
}

bool fmodel_reply(const fmodel_call *call, fmodel_text *text, bool *is_error) {
    const invoices_answered_files *answered = call->answered;
    uint64_t parts = (uint64_t)answered->text_bytes + answered->path_len + answered->drive_id_len;
    *is_error = true;
    if (parts != call->tail_bytes) return fmodel_broken_text(text);
    if (answered->outcome < INVOICES_OUTCOME_READ || answered->outcome == INVOICES_OUTCOME_BROKEN) return fmodel_broken_text(text);
    if (answered->outcome > INVOICES_OUTCOME_REFUSED) {
        if (!arguments_hold(answered)) return fmodel_broken_text(text);
        fmodel_put_bytes(text, call->tail, answered->text_bytes);
        fmodel_put(text, "\n");
        return true;
    }
    if (!outcome_holds(call)) return fmodel_broken_text(text);
    *is_error = answered->outcome == INVOICES_OUTCOME_REFUSED;
    if (answered->call.ticket.tool == MODEL_WAITING) return fmodel_waiting(call, text);
    return answered->call.ticket.tool == MODEL_FILE ? fmodel_file(call, text) : fmodel_reading(call, text);
}
