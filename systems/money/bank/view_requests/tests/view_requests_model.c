#include "systems/money/bank/view_requests/tests/view_requests_model.h"

#include <string.h>

#include "systems/money/bank/view_card/tests/view_card_model.h"

static const char unavailable[] = "the bank tools are not available.\n";

static rqm_reply reply_broken(void) {
    view_card_model_reset();
    view_card_model_put(unavailable);
    return (rqm_reply){.text = {view_card_model_chars(), model_length()}, .is_error = true};
}

static rqm_reply reply_text(core_str_t tail) {
    view_card_model_reset();
    view_card_model_put_bytes(tail.ptr, tail.len);
    view_card_model_put("\n");
    return (rqm_reply){.text = {view_card_model_chars(), model_length()}, .is_error = true};
}

static rqm_reply reply_done(bool is_error) {
    return (rqm_reply){.text = {view_card_model_chars(), model_length()}, .is_error = is_error};
}

static void not_recorded(uint16_t tool) {
    view_card_model_reset();
    if (tool == VIEW_REQUESTS_TOOL_REQUEST_PAYMENT) view_card_model_put("Not requested");
    else view_card_model_put(tool == VIEW_REQUESTS_TOOL_MARK_PAID ? "Not marked" : "Not cancelled");
    view_card_model_put(": the change could not be recorded.\n");
}

static rqm_reply reply_broken_outcome(const bank_answered_requests *answered, core_str_t tail) {
    if (tail.len > 0u) return reply_text(tail);
    if (answered->refusal != BANK_REFUSAL_NOT_RECORDED || answered->call.ticket.tool == VIEW_REQUESTS_TOOL_LIST) return reply_broken();
    not_recorded(answered->call.ticket.tool);
    return reply_done(true);
}

static rqm_reply reply_read(const rqm_state *state, const bank_answered_requests *answered, core_str_t tail) {
    if (tail.len > 0u || !rqm_read_valid(state, answered)) return reply_broken();
    view_card_model_reset();
    if (answered->request == 0u) rqm_list(state, answered);
    else rqm_one(state, answered);
    return reply_done(false);
}

static rqm_reply reply_change(const rqm_state *state, const bank_answered_requests *answered, core_str_t tail) {
    uint16_t tool = answered->call.ticket.tool;
    view_card_model_reset();
    if (tool == VIEW_REQUESTS_TOOL_REQUEST_PAYMENT && rqm_requested_valid(answered, tail)) {
        rqm_requested(state, answered, tail);
        return reply_done(false);
    }
    if (tool == VIEW_REQUESTS_TOOL_REQUEST_PAYMENT || tail.len > 0u || !rqm_closed_valid(state, answered)) return reply_broken();
    rqm_closed(state, answered);
    return reply_done(false);
}

static rqm_reply reply_refused(const rqm_state *state, const bank_answered_requests *answered, core_str_t tail) {
    uint16_t tool = answered->call.ticket.tool;
    view_card_model_reset();
    if (tool == VIEW_REQUESTS_TOOL_REQUEST_PAYMENT && rqm_request_refusal_valid(answered, tail)) {
        rqm_request_refused(answered, tail);
        return reply_done(true);
    }
    if (tool == VIEW_REQUESTS_TOOL_LIST || tool == VIEW_REQUESTS_TOOL_REQUEST_PAYMENT) return reply_broken();
    if (tail.len > 0u || !rqm_close_refusal_valid(answered)) return reply_broken();
    rqm_close_refused(state, answered);
    return reply_done(true);
}

rqm_reply rqm_reply_of(const rqm_state *state, const bank_answered_requests *answered, core_str_t tail) {
    uint16_t tool = answered->call.ticket.tool;
    if (tool < VIEW_REQUESTS_TOOL_REQUEST_PAYMENT || tool > VIEW_REQUESTS_TOOL_CANCEL || answered->text_bytes != tail.len) {
        return reply_broken();
    }
    switch (answered->outcome) {
    case BANK_OUTCOME_BAD_ARGUMENTS: return tail.len == 0u ? reply_broken() : reply_text(tail);
    case BANK_OUTCOME_BROKEN: return reply_broken_outcome(answered, tail);
    case BANK_OUTCOME_READ: return reply_read(state, answered, tail);
    case BANK_OUTCOME_DONE: return reply_change(state, answered, tail);
    case BANK_OUTCOME_REFUSED: return reply_refused(state, answered, tail);
    default: return reply_broken();
    }
}
