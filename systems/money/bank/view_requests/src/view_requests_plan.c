#include <stdbool.h>
#include <stdint.h>

#include "systems/money/bank/view_requests/src/view_requests_glue.h"

static view_requests_plan view_requests_broken(void) {
    return (view_requests_plan){.fill = view_requests_fill_broken, .is_error = 1};
}

static view_requests_plan view_requests_error_plan(rows_fill_fn fill) {
    return (view_requests_plan){.fill = fill, .is_error = 1};
}

static view_requests_plan view_requests_text_plan(const view_requests_subject *subject) {
    if (subject->text.len == 0u) return view_requests_broken();
    return view_requests_error_plan(view_requests_fill_bad_arguments);
}

static view_requests_plan view_requests_broken_plan(const view_requests_subject *subject) {
    const bank_answered_requests *answered = subject->answered;
    if (subject->text.len > 0u) return view_requests_error_plan(view_requests_fill_bad_arguments);
    if (answered->refusal != BANK_REFUSAL_NOT_RECORDED || answered->call.ticket.tool == VIEW_REQUESTS_TOOL_LIST) {
        return view_requests_broken();
    }
    return view_requests_error_plan(view_requests_fill_not_recorded);
}

static view_requests_plan view_requests_read_plan(const view_requests_subject *subject) {
    if (!view_requests_books_held(subject) || !view_requests_read_holds(subject)) return view_requests_broken();
    return (view_requests_plan){.fill = subject->answered->request == 0u ? view_requests_fill_list : view_requests_fill_one};
}

static view_requests_plan view_requests_done_plan(const view_requests_subject *subject) {
    uint16_t tool = subject->answered->call.ticket.tool;
    if (!view_requests_books_held(subject)) return view_requests_broken();
    if (tool == VIEW_REQUESTS_TOOL_REQUEST_PAYMENT && view_requests_requested_holds(subject)) {
        return (view_requests_plan){.fill = view_requests_fill_requested};
    }
    if (!view_requests_closed_holds(subject)) return view_requests_broken();
    return (view_requests_plan){.fill = tool == VIEW_REQUESTS_TOOL_MARK_PAID ? view_requests_fill_marked : view_requests_fill_cancelled};
}

static view_requests_plan view_requests_refused_plan(const view_requests_subject *subject) {
    uint16_t tool = subject->answered->call.ticket.tool;
    if (!view_requests_books_held(subject)) return view_requests_broken();
    if (tool == VIEW_REQUESTS_TOOL_REQUEST_PAYMENT && view_requests_request_refusal_holds(subject)) {
        return view_requests_error_plan(view_requests_fill_request_refused);
    }
    if (tool == VIEW_REQUESTS_TOOL_LIST || tool == VIEW_REQUESTS_TOOL_REQUEST_PAYMENT) return view_requests_broken();
    if (!view_requests_close_refusal_holds(subject)) return view_requests_broken();
    return view_requests_error_plan(view_requests_fill_close_refused);
}

view_requests_plan view_requests_plan_for(const view_requests_subject *subject) {
    const bank_answered_requests *answered = subject->answered;
    uint16_t tool = answered->call.ticket.tool;
    if (tool < VIEW_REQUESTS_TOOL_REQUEST_PAYMENT || tool > VIEW_REQUESTS_TOOL_CANCEL) return view_requests_broken();
    if (answered->text_bytes != subject->text.len) return view_requests_broken();
    switch (answered->outcome) {
    case BANK_OUTCOME_BAD_ARGUMENTS: return view_requests_text_plan(subject);
    case BANK_OUTCOME_BROKEN: return view_requests_broken_plan(subject);
    case BANK_OUTCOME_READ: return view_requests_read_plan(subject);
    case BANK_OUTCOME_DONE: return view_requests_done_plan(subject);
    case BANK_OUTCOME_REFUSED: return view_requests_refused_plan(subject);
    default: return view_requests_broken();
    }
}
