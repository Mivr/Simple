#include <stdbool.h>
#include <stdint.h>

#include "systems/demo_tally/counts/counter/src/counter_glue.h"

static bool counter_call_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    if (call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

static bool counter_held(const ev_view *view, uint32_t counter, int64_t *held) {
    const counter_totals *totals = counter_read_totals(view);
    if (totals == NULL || counter == 0u || counter > COUNTS_COUNTERS) return false;
    *held = totals->total[counter - 1u];
    return counter_total_fits(*held);
}

static void counter_answer(ev_out *out, const counts_answered *answered) {
    (void)counter_emit_answered(out, answered);
}

static void counter_answer_added(ev_out *out, counts_answered *answered, int64_t held) {
    answered->total = held;
    answered->outcome = COUNTS_OUTCOME_FULL;
    if (counter_total_fits(held + answered->amount)) {
        answered->total = held + answered->amount;
        answered->outcome = COUNTS_OUTCOME_ADDED;
    }
    counter_answer(out, answered);
}

void counter_on_ask_add(const ev_view *view, const ev_head *head, const counts_ask_add *event, ev_out *out) {
    counts_answered answered = {.call = event->call, .outcome = COUNTS_OUTCOME_BROKEN};
    int64_t held = 0;
    (void)head;
    if (!counter_call_holds(&event->call)) return;
    if (event->amount < -COUNTS_AMOUNT_LIMIT || event->amount > COUNTS_AMOUNT_LIMIT || !counter_held(view, event->counter, &held)) {
        counter_answer(out, &answered);
        return;
    }
    answered.counter = event->counter;
    answered.amount = event->amount;
    counter_answer_added(out, &answered, held);
}

void counter_on_ask_show(const ev_view *view, const ev_head *head, const counts_ask_show *event, ev_out *out) {
    counts_answered answered = {.call = event->call, .outcome = COUNTS_OUTCOME_BROKEN};
    int64_t held = 0;
    (void)head;
    if (!counter_call_holds(&event->call)) return;
    if (counter_held(view, event->counter, &held)) {
        answered.counter = event->counter;
        answered.total = held;
        answered.outcome = COUNTS_OUTCOME_SHOWN;
    }
    counter_answer(out, &answered);
}
