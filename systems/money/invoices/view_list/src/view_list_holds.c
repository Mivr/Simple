#include <stdbool.h>
#include <stdint.h>

#include "systems/money/invoices/view_list/src/view_list_glue.h"

bool invoices_lines_refusal_needs_record(uint16_t tool, uint8_t reason) {
    switch (tool) {
    case VIEW_LIST_TOOL_CORRECT:
    case VIEW_LIST_TOOL_UNLINK: return reason == INVOICES_REJECT_REQUEST_ACTIVE;
    case VIEW_LIST_TOOL_LINK: return reason == INVOICES_REJECT_NOT_PAYABLE || reason == INVOICES_REJECT_ALREADY_LINKED;
    case VIEW_LIST_TOOL_MARK: return reason == INVOICES_REJECT_ALREADY_MARKED || reason == INVOICES_REJECT_LINKED;
    default: return false;
    }
}

static bool view_list_list_holds(const invoices_answered_list *answered) {
    if (answered->status < INVOICES_LIST_UNPAID || answered->status > INVOICES_LIST_PROBLEMS) return false;
    if (answered->from_day != 0 && answered->to_day != 0 && answered->to_day < answered->from_day) return false;
    return answered->supplier_bytes <= INVOICES_SUPPLIER_FILTER_MAX;
}

static bool view_list_get_holds(const view_list_subject *subject) {
    const invoices_answered_list *answered = subject->answered;
    bool known = money_invoices_exists(subject->world.invoices, answered->invoice);
    if (answered->supplier_bytes != 0u) return false;
    return answered->by_md5 != 0u ? (answered->invoice == 0u || known) : known;
}

static bool view_list_result_holds(const invoices_answered_list *answered) {
    uint16_t tool = answered->call.ticket.tool;
    bool both = tool == VIEW_LIST_TOOL_CORRECT || tool == VIEW_LIST_TOOL_LINK;
    if (answered->outcome == INVOICES_OUTCOME_REFUSED) {
        return answered->refusal >= INVOICES_REJECT_BAD_FIELD && answered->refusal <= INVOICES_REJECT_MAX;
    }
    if (answered->result == INVOICES_RESULT_UNCHANGED) return both;
    if (tool == VIEW_LIST_TOOL_CORRECT && answered->given == 0u) return false;
    return answered->result == INVOICES_RESULT_DONE;
}

static bool view_list_change_holds(const view_list_subject *subject) {
    const invoices_answered_list *answered = subject->answered;
    bool needs = answered->outcome == INVOICES_OUTCOME_DONE ||
                 invoices_lines_refusal_needs_record(answered->call.ticket.tool, answered->refusal);
    if (answered->supplier_bytes != 0u || !view_list_result_holds(answered)) return false;
    return !needs || money_invoices_exists(subject->world.invoices, answered->invoice);
}

bool view_list_holds(const view_list_subject *subject) {
    const invoices_answered_list *answered = subject->answered;
    if (answered->text_bytes != 0u) return false;
    if (answered->call.ticket.tool == VIEW_LIST_TOOL_LIST) return view_list_list_holds(answered);
    if (answered->call.ticket.tool == VIEW_LIST_TOOL_GET) return view_list_get_holds(subject);
    return view_list_change_holds(subject);
}
