#include <string.h>

#include "systems/money/books/planner/src/planner_glue.h"

static const int64_t PLANNER_MICROSECONDS = 1000000;

bool planner_call_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    if (call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

static rules_inputs planner_inputs_of(const ev_view *view) {
    rules_inputs reads = {.book = planner_read_book(view), .matches = planner_read_matches(view),
                          .ledger = planner_read_ledger(view), .invoices = planner_read_invoices(view),
                          .bank = planner_read_bank(view), .draft = NULL};
    return reads;
}

static bool planner_reads_whole(const planner_run *run) {
    const rules_inputs *reads = &run->rules;
    if (reads->book == NULL || reads->matches == NULL || reads->ledger == NULL) return false;
    return reads->invoices != NULL && reads->bank != NULL && run->months != NULL;
}

static void planner_closed_fill(planner_run *run) {
    recon_closed *closed = &run->scratch->closed;
    uint32_t count;
    recon_closed_clear(closed);
    count = monthend_closed_months(run->months, closed->month_day, RECON_CLOSED_CAP);
    closed->count = count < RECON_CLOSED_CAP ? count : RECON_CLOSED_CAP;
}

static int64_t planner_seconds_of(const ev_head *head) {
    if (!ev_time_known(head) || head->time_us < PLANNER_MICROSECONDS) return 0;
    return head->time_us / PLANNER_MICROSECONDS;
}

bool planner_run_open(planner_run *run, const ev_view *view, const ev_head *head, ev_out *out) {
    uint32_t bytes = 0;
    memset(run, 0, sizeof *run);
    run->out = out;
    run->rules = planner_inputs_of(view);
    run->months = planner_read_months(view);
    run->scratch = ev_scratch(out, &bytes);
    if (run->scratch == NULL || bytes < sizeof(planner_scratch) || !planner_reads_whole(run)) return false;
    recon_draft_clear(&run->scratch->draft);
    run->scratch->rejected = 0;
    run->scratch->full = 0;
    run->rules.draft = &run->scratch->draft;
    run->recon = (recon_reads){.book = run->rules.matches, .ledger = run->rules.ledger,
                               .invoices = run->rules.invoices, .bank = run->rules.bank,
                               .closed = &run->scratch->closed};
    planner_closed_fill(run);
    run->seconds = planner_seconds_of(head);
    return true;
}

books_answered planner_answer_of(const call_request *call, uint8_t outcome) {
    books_answered answered;
    memset(&answered, 0, sizeof answered);
    answered.call = *call;
    answered.outcome = outcome;
    return answered;
}

void planner_answer(planner_run *run, const books_answered *answered, uint32_t tail_bytes) {
    core_str_t text = {run->scratch->text, tail_bytes};
    books_answered sent = *answered;
    if (tail_bytes > BOOKS_ANSWERED_TEXT_MAX) text.len = BOOKS_ANSWERED_TEXT_MAX;
    sent.text_bytes = (uint16_t)text.len;
    (void)planner_emit_answered_match(run->out, &sent, text);
}

void planner_broken(ev_out *out, const call_request *call) {
    books_answered answered = planner_answer_of(call, BOOKS_OUTCOME_BROKEN);
    core_str_t none = {NULL, 0};
    (void)planner_emit_answered_match(out, &answered, none);
}

void planner_refuse(planner_run *run, books_answered *answered, const planner_failure *failure) {
    answered->outcome = BOOKS_OUTCOME_REFUSED;
    answered->refusal = failure->kind;
    answered->item = failure->member;
    answered->reopens = failure->reason;
    if (failure->match != 0u) answered->match = failure->match;
    planner_answer(run, answered, 0);
}

planner_failure planner_failing(uint8_t kind, uint32_t member, uint8_t reason, uint32_t match) {
    planner_failure failure = {.kind = kind, .member = (uint8_t)member, .reason = reason, .reserved = 0,
                               .match = match};
    return failure;
}

bool planner_add_checked(int64_t left, int64_t right, int64_t *sum) {
    if ((right > 0 && left > INT64_MAX - right) || (right < 0 && left < INT64_MIN - right)) return false;
    *sum = left + right;
    return true;
}

int64_t planner_magnitude(int64_t value) {
    if (value == INT64_MIN) return INT64_MAX;
    return value < 0 ? -value : value;
}

uint32_t planner_members_used(const rules_plan *plan) {
    return plan->count < RULES_PLAN_MAX ? plan->count : RULES_PLAN_MAX;
}
