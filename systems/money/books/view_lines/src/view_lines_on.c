#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/view_lines/src/view_lines_glue.h"

static view_lines_plan view_lines_broken(void) {
    return (view_lines_plan){.fill = view_lines_fill_broken, .is_error = 1};
}

static view_lines_plan view_lines_silence(void) {
    return (view_lines_plan){.silent = 1};
}

static bool view_lines_owns(uint16_t tool) {
    return tool < VIEW_LINES_TOOLS || tool >= BOOKS_TOOLS;
}

static bool view_lines_readable(const view_lines_subject *subject) {
    const view_lines_inputs *reads = &subject->reads;
    return reads->book != NULL && reads->matches != NULL && reads->ledger != NULL && reads->scratch != NULL;
}

static bool view_lines_query_ok(const books_answered *answered) {
    bool source = answered->source == BOOKS_FROM_BANK || answered->source == BOOKS_FROM_CASH;
    bool status = answered->status >= BOOKS_STATUS_UNMATCHED && answered->status <= BOOKS_STATUS_ALL;
    bool account = answered->account <= BOOKS_ACCOUNTS_MAX && (answered->account == 0u || answered->source == BOOKS_FROM_BANK);
    bool days = answered->from_day <= answered->to_day && (int64_t)answered->to_day - answered->from_day < VIEW_LINES_RANGE_DAYS;
    return source && status && account && days && answered->offset <= BOOKS_OFFSET_MAX;
}

static view_lines_plan view_lines_text_plan(uint32_t tail_bytes) {
    if (tail_bytes == 0u) return view_lines_broken();
    return (view_lines_plan){.fill = view_lines_fill_text, .is_error = 1};
}

static bool view_lines_write_outcome(uint8_t outcome) {
    return outcome == BOOKS_OUTCOME_DONE || outcome == BOOKS_OUTCOME_UNCHANGED || outcome == BOOKS_OUTCOME_REFUSED;
}

static view_lines_plan view_lines_write_plan(const view_lines_subject *subject, uint32_t tail_bytes) {
    const books_answered *answered = subject->answered;
    bool taken = answered->refusal == VIEW_LINES_REFUSAL_LABEL_TAKEN && answered->outcome == BOOKS_OUTCOME_REFUSED;
    bool account = answered->call.ticket.tool == VIEW_LINES_TOOL_SET_ACCOUNT;
    if (!view_lines_write_outcome(answered->outcome) || (tail_bytes != 0u && !(taken && account))) return view_lines_broken();
    return (view_lines_plan){.fill = account ? view_lines_fill_set_account : view_lines_fill_statement,
                             .is_error = view_lines_write_failed(subject) ? 1u : 0u};
}

static view_lines_plan view_lines_read_plan(const view_lines_subject *subject, uint32_t tail_bytes) {
    const books_answered *answered = subject->answered;
    bool lines = answered->call.ticket.tool == VIEW_LINES_TOOL_LINES;
    if (answered->outcome != BOOKS_OUTCOME_READ || tail_bytes != 0u) return view_lines_broken();
    if (lines && !view_lines_query_ok(answered)) return view_lines_broken();
    return (view_lines_plan){.fill = lines ? view_lines_fill_lines : view_lines_fill_accounts};
}

view_lines_plan view_lines_plan_for(const view_lines_subject *subject, uint32_t tail_bytes) {
    const books_answered *answered = subject->answered;
    uint16_t tool = answered->call.ticket.tool;
    bool text = answered->outcome == BOOKS_OUTCOME_BAD_ARGUMENTS || answered->outcome == BOOKS_OUTCOME_BROKEN;
    if (!view_lines_owns(tool)) return view_lines_silence();
    if (answered->text_bytes != tail_bytes) return view_lines_broken();
    if (text) return view_lines_text_plan(tail_bytes);
    if (!view_lines_readable(subject) || tool >= VIEW_LINES_TOOLS || tool == VIEW_LINES_TOOL_SUBMIT_LINES) {
        return view_lines_broken();
    }
    if (tool == VIEW_LINES_TOOL_ACCOUNTS || tool == VIEW_LINES_TOOL_LINES) return view_lines_read_plan(subject, tail_bytes);
    return view_lines_write_plan(subject, tail_bytes);
}

static void view_lines_reply(const void *subject, view_lines_plan plan, uint64_t conn, ev_out *out) {
    rows_reply reply = {.fill = plan.fill, .subject = subject, .is_error = plan.is_error};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, conn, &fixed);
    unsigned char *tail = view_lines_emit_call_reply(out, &fixed, bytes);
    if (tail == NULL) return;
    if (bytes > 0u) rows_fill(&reply, tail, bytes);
    ev_commit(out);
}

void view_lines_on_answered(const ev_view *view, const ev_head *head, const books_answered *event, ev_out *out) {
    uint32_t tail_bytes = 0;
    uint32_t scratch_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    void *scratch = ev_scratch(out, &scratch_bytes);
    view_lines_subject subject = {.answered = event, .text = {.ptr = (const char *)tail, .len = tail_bytes}};
    view_lines_plan plan;
    (void)head;
    subject.reads = (view_lines_inputs){.book = view_lines_read_book(view), .matches = view_lines_read_matches(view),
                                       .ledger = view_lines_read_ledger(view)};
    if (scratch != NULL && scratch_bytes == sizeof(view_lines_scratch)) subject.reads.scratch = scratch;
    plan = view_lines_plan_for(&subject, tail_bytes);
    if (plan.silent != 0u) return;
    if (plan.fill == view_lines_fill_lines) view_lines_collect(&subject);
    view_lines_reply(&subject, plan, event->call.ticket.conn, out);
}

static bool view_lines_batch_outcome(uint8_t outcome) {
    return outcome == BOOKS_OUTCOME_DONE || outcome == BOOKS_OUTCOME_UNCHANGED || outcome == BOOKS_OUTCOME_REFUSED;
}

static bool view_lines_batch_counted(const books_answered_batch *answered, uint32_t tail_bytes) {
    if (answered->line_count < 1u || answered->line_count > BOOKS_SUBMIT_LINES_MAX) return false;
    return tail_bytes == (uint32_t)answered->line_count * sizeof(books_line_result);
}

view_lines_plan view_lines_plan_batch(const view_lines_batch_subject *subject, uint32_t tail_bytes) {
    const books_answered_batch *answered = subject->answered;
    uint16_t tool = answered->call.ticket.tool;
    bool valid = view_lines_batch_outcome(answered->outcome) && view_lines_batch_counted(answered, tail_bytes);
    if (!view_lines_owns(tool)) return view_lines_silence();
    if (tool != VIEW_LINES_TOOL_SUBMIT_LINES || !valid || subject->book == NULL) return view_lines_broken();
    return (view_lines_plan){.fill = view_lines_fill_batch, .is_error = view_lines_batch_succeeded(subject) ? 0u : 1u};
}

void view_lines_on_answered_batch(const ev_view *view, const ev_head *head, const books_answered_batch *event,
                                  ev_out *out) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    view_lines_batch_subject subject = {.answered = event, .results = tail, .book = view_lines_read_book(view)};
    view_lines_plan plan = view_lines_plan_batch(&subject, tail_bytes);
    (void)head;
    if (plan.silent != 0u) return;
    view_lines_reply(&subject, plan, event->call.ticket.conn, out);
}
