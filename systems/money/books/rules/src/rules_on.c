#include <string.h>

#include "systems/money/books/rules/src/rules_glue.h"

static bool rules_call_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    if (call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

static int32_t rules_day_or_zero(int32_t day) {
    return day >= 0 && day <= BOOKS_DAY_MAX ? day : 0;
}

static books_answered rules_answer_of(const books_suggest *event) {
    books_answered answered;
    memset(&answered, 0, sizeof answered);
    answered.call = event->call;
    answered.outcome = BOOKS_OUTCOME_READ;
    answered.from_day = rules_day_or_zero(event->from_day);
    answered.to_day = rules_day_or_zero(event->to_day);
    answered.month_given = event->month_given <= 1u ? event->month_given : 0u;
    answered.month_day = answered.month_given != 0u ? answered.from_day : 0;
    answered.offset = event->offset <= UINT16_MAX ? event->offset : 0u;
    answered.account = event->account <= BOOKS_ACCOUNTS_MAX ? event->account : 0u;
    answered.source = event->source <= BOOKS_FROM_CASH ? event->source : 0u;
    return answered;
}

static books_answered rules_broken_of(const books_suggest *event) {
    books_answered answered;
    memset(&answered, 0, sizeof answered);
    answered.call = event->call;
    answered.outcome = BOOKS_OUTCOME_BROKEN;
    return answered;
}

static rules_inputs rules_inputs_of(const ev_view *view) {
    rules_inputs reads = {.book = rules_read_book(view), .matches = rules_read_matches(view),
                          .ledger = rules_read_ledger(view), .invoices = rules_read_invoices(view),
                          .bank = rules_read_bank(view), .draft = NULL};
    return reads;
}

void rules_on_suggest(const ev_view *view, const ev_head *head, const books_suggest *event, ev_out *out) {
    rules_inputs reads = rules_inputs_of(view);
    rules_range range = {.from_day = event->from_day, .to_day = event->to_day, .account = event->account,
                         .source = event->source};
    rules_tally tally = {.items = 0, .certain = 0};
    books_answered answered;
    (void)head;
    if (!rules_call_holds(&event->call) || event->reserved != 0u) return;
    answered = rules_answer_of(event);
    if (!rules_tally_of(&reads, &range, &tally)) answered = rules_broken_of(event);
    answered.count = tally.items;
    answered.item = tally.certain;
    if (rules_emit_answered_match(out, &answered, 0) == NULL) return;
    ev_commit(out);
}
