#include <stdint.h>
#include <string.h>

#include "systems/money/books/monthcheck/src/monthcheck_inner.h"

static bool call_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    if (call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

static void answer(const monthcheck_closing *closing, books_answered *answered) {
    int32_t month_day = closing->event->month_day;
    answered->call = closing->event->call;
    answered->month_day = month_day >= 0 && month_day <= BOOKS_DAY_MAX ? month_day : 0;
    (void)monthcheck_emit_answered_status(closing->out, answered);
}

static void refuse(const monthcheck_closing *closing, books_answered *answered, uint8_t reason) {
    books_monthend_rejected rejected = monthend_rejected_of(BOOKS_REQUEST_MONTHEND_CLOSE, closing->event->month_day,
                                                            reason, 0);
    if (!monthcheck_emit_monthend_rejected(closing->out, &rejected)) return;
    answered->outcome = BOOKS_OUTCOME_REFUSED;
    answered->reason = reason;
    answer(closing, answered);
}

void monthcheck_on_close(const ev_view *view, const ev_head *head, const books_monthend_close *event, ev_out *out) {
    monthcheck_closing closing = {.event = event, .out = out, .seconds = monthcheck_seconds(head)};
    books_monthend_closed closed = {.month_day = event->month_day, .person = event->call.ticket.person};
    books_answered answered;
    uint8_t decision = MONTHEND_UNCHECKED;
    memset(&answered, 0, sizeof answered);
    if (!call_holds(&event->call)) return;
    if (monthcheck_inputs_of(view, &closing.inputs)) decision = monthcheck_close_decide(&closing, &closed, &answered);
    if (decision == MONTHEND_EMIT && !monthcheck_emit_monthend_closed(out, &closed)) return;
    if (decision == MONTHEND_EMIT || decision == MONTHEND_UNCHECKED) {
        answered.outcome = decision == MONTHEND_EMIT ? BOOKS_OUTCOME_DONE : BOOKS_OUTCOME_BROKEN;
        answer(&closing, &answered);
        return;
    }
    refuse(&closing, &answered, decision);
}
