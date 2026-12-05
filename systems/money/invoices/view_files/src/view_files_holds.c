#include <stdbool.h>
#include <stdint.h>

#include "systems/money/invoices/view_files/src/view_files_glue.h"

static bool view_files_quiet(const invoices_answered_files *answered) {
    return answered->text_bytes == 0u && answered->offset == 0u && answered->include_unreadable == 0u;
}

static bool view_files_reason_holds(const invoices_answered_files *answered) {
    return answered->refusal >= INVOICES_REJECT_BAD_FIELD && answered->refusal <= INVOICES_REJECT_MAX;
}

static bool view_files_result_holds(const invoices_answered_files *answered) {
    return answered->result == INVOICES_RESULT_DONE || answered->result == INVOICES_RESULT_UNCHANGED;
}

static bool view_files_file_holds(const view_files_subject *subject) {
    const invoices_answered_files *answered = subject->answered;
    uint8_t allowed = INVOICES_FILES_TOPPED_UP | INVOICES_FILES_TEXT_INCOMPLETE;
    if (!view_files_quiet(answered) || answered->reading_state != 0u) return false;
    if (answered->outcome == INVOICES_OUTCOME_REFUSED) return view_files_reason_holds(answered);
    if (!view_files_result_holds(answered) || !money_invoices_exists(subject->world.invoices, answered->invoice)) return false;
    if (answered->path_len == 0u || answered->drive_id_len == 0u || (answered->flags & ~allowed) != 0u) return false;
    return answered->result == INVOICES_RESULT_UNCHANGED || answered->flags == 0u;
}

static bool view_files_waiting_holds(const invoices_answered_files *answered) {
    if (answered->text_bytes != 0u || answered->path_len != 0u || answered->drive_id_len != 0u) return false;
    if (answered->invoice != 0u || answered->result != INVOICES_RESULT_NONE || answered->refusal != 0u) return false;
    return answered->reading_state == 0u && answered->flags == 0u && answered->include_unreadable <= 1u;
}

static bool invoices_lines_refused_reading_holds(const view_files_subject *subject) {
    const invoices_answered_files *answered = subject->answered;
    bool needs = answered->refusal == INVOICES_REJECT_PERSON_DECIDED || answered->refusal == INVOICES_REJECT_ALREADY_READ;
    return view_files_reason_holds(answered) && (!needs || money_invoices_exists(subject->world.invoices, answered->invoice));
}

static bool view_files_reading_holds(const view_files_subject *subject) {
    const invoices_answered_files *answered = subject->answered;
    uint8_t allowed = INVOICES_FILES_TEXT_INCOMPLETE | INVOICES_FILES_IBANS_FULL;
    if (!view_files_quiet(answered) || answered->path_len != 0u || answered->drive_id_len != 0u) return false;
    if (answered->outcome == INVOICES_OUTCOME_REFUSED) return invoices_lines_refused_reading_holds(subject);
    if (!view_files_result_holds(answered) || !money_invoices_exists(subject->world.invoices, answered->invoice)) return false;
    if (answered->reading_state < INVOICES_READ || answered->reading_state > INVOICES_SKIPPED) return false;
    return (answered->flags & ~allowed) == 0u;
}

bool view_files_holds(const view_files_subject *subject) {
    uint16_t tool = subject->answered->call.ticket.tool;
    if (tool == VIEW_FILES_TOOL_LIST_FILES) return view_files_waiting_holds(subject->answered);
    if (tool == VIEW_FILES_TOOL_SUBMIT_FILE) return view_files_file_holds(subject);
    return view_files_reading_holds(subject);
}
