#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/view_status/src/view_status_glue.h"

static view_status_plan view_status_broken(void) {
    return (view_status_plan){.fill = view_status_fill_broken, .is_error = 1};
}

static view_status_plan view_status_silence(void) {
    return (view_status_plan){.silent = 1};
}

static bool view_status_owns(uint16_t tool) {
    return tool == VIEW_STATUS_TOOL_STATUS || tool == VIEW_STATUS_TOOL_CONFIRM || tool == VIEW_STATUS_TOOL_CLOSE ||
           tool == VIEW_STATUS_TOOL_REOPEN;
}

bool view_status_readable(const view_status_subject *subject) {
    const monthcheck_inputs *reads = &subject->reads;
    return subject->scratch != NULL && reads->bank != NULL && reads->months != NULL && reads->recon != NULL && reads->fiscal != NULL &&
           reads->ledger != NULL && reads->invoices != NULL && reads->sales != NULL && reads->venue != NULL;
}

static view_status_plan view_status_text_plan(const view_status_subject *subject, uint32_t tail_bytes) {
    bool close = subject->answered->call.ticket.tool == VIEW_STATUS_TOOL_CLOSE;
    if (tail_bytes > 0u) return (view_status_plan){.fill = view_status_fill_text, .is_error = 1};
    if (close && view_status_readable(subject)) return (view_status_plan){.fill = view_status_fill_close_broken, .is_error = 1, .needs_list = 1};
    return view_status_broken();
}

static view_status_plan view_status_close_plan(const view_status_subject *subject, uint32_t tail_bytes) {
    const books_answered *answered = subject->answered;
    bool done = answered->outcome == BOOKS_OUTCOME_DONE;
    bool refused = answered->outcome == BOOKS_OUTCOME_REFUSED;
    if (tail_bytes != 0u || (!done && !refused)) return view_status_broken();
    if (done && monthend_month_of(subject->reads.months, answered->month_day) == NULL) return view_status_broken();
    return (view_status_plan){.fill = view_status_fill_close, .is_error = done ? 0u : 1u};
}

static view_status_plan view_status_reopen_plan(const books_answered *answered, uint32_t tail_bytes) {
    bool done = answered->outcome == BOOKS_OUTCOME_DONE;
    if ((!done && answered->outcome != BOOKS_OUTCOME_REFUSED) || tail_bytes > VIEW_STATUS_NOTE_MAX) return view_status_broken();
    if (done && tail_bytes == 0u) return view_status_broken();
    return (view_status_plan){.fill = view_status_fill_reopen, .is_error = done ? 0u : 1u};
}

static view_status_plan view_status_confirm_plan(const books_answered *answered, uint32_t tail_bytes) {
    uint8_t outcome = answered->outcome;
    bool known = outcome == BOOKS_OUTCOME_DONE || outcome == BOOKS_OUTCOME_UNCHANGED || outcome == BOOKS_OUTCOME_REFUSED;
    if (!known || tail_bytes > BOOKS_MARK_NOTE_MAX) return view_status_broken();
    return (view_status_plan){.fill = view_status_fill_confirm, .is_error = outcome == BOOKS_OUTCOME_REFUSED ? 1u : 0u,
                              .needs_list = 1};
}

static view_status_plan view_status_stored_plan(const view_status_subject *subject, uint32_t tail_bytes) {
    const books_answered *answered = subject->answered;
    uint16_t tool = answered->call.ticket.tool;
    if (tool == VIEW_STATUS_TOOL_STATUS) {
        if (answered->outcome != BOOKS_OUTCOME_READ || tail_bytes != 0u) return view_status_broken();
        return (view_status_plan){.fill = view_status_fill_status, .needs_list = 1};
    }
    if (tool == VIEW_STATUS_TOOL_CONFIRM) return view_status_confirm_plan(answered, tail_bytes);
    if (tool == VIEW_STATUS_TOOL_CLOSE) return view_status_close_plan(subject, tail_bytes);
    return view_status_reopen_plan(answered, tail_bytes);
}

view_status_plan view_status_plan_for(const view_status_subject *subject, uint32_t tail_bytes) {
    const books_answered *answered = subject->answered;
    bool text = answered->outcome == BOOKS_OUTCOME_BAD_ARGUMENTS || answered->outcome == BOOKS_OUTCOME_BROKEN;
    if (!view_status_owns(answered->call.ticket.tool)) return view_status_silence();
    if (answered->text_bytes != tail_bytes) return view_status_broken();
    if (text) return view_status_text_plan(subject, tail_bytes);
    if (!view_status_readable(subject)) return view_status_broken();
    return view_status_stored_plan(subject, tail_bytes);
}

int32_t view_status_today(const ev_head *head) {
    int64_t seconds = 0;
    if (ev_time_known(head) && head->time_us >= VIEW_STATUS_MICROSECONDS) seconds = head->time_us / VIEW_STATUS_MICROSECONDS;
    return eutime_local_day(seconds, VIEW_STATUS_UTC_OFFSET_S);
}

void view_status_collect(view_status_subject *subject) {
    view_status_scratch *scratch = subject->scratch;
    int32_t month = subject->answered->month_day;
    subject->listed = monthcheck_check(&subject->reads, month, subject->today, &scratch->list) ? 1u : 0u;
    if (subject->answered->call.ticket.tool != VIEW_STATUS_TOOL_CLOSE || subject->listed == 0u) return;
    subject->figured = monthcheck_figures(&subject->reads, month, &scratch->figures) ? 1u : 0u;
}

static void view_status_reply(const void *subject, view_status_plan plan, uint64_t conn, ev_out *out) {
    rows_reply reply = {.fill = plan.fill, .subject = subject, .is_error = plan.is_error};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, conn, &fixed);
    unsigned char *tail = view_status_emit_call_reply(out, &fixed, bytes);
    if (tail == NULL) return;
    if (bytes > 0u) rows_fill(&reply, tail, bytes);
    ev_commit(out);
}

void view_status_on_answered(const ev_view *view, const ev_head *head, const books_answered *event, ev_out *out) {
    uint32_t tail_bytes = 0;
    uint32_t scratch_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    void *scratch = ev_scratch(out, &scratch_bytes);
    view_status_subject subject = {.answered = event, .text = {.ptr = (const char *)tail, .len = tail_bytes},
                                   .today = view_status_today(head)};
    view_status_plan plan;
    subject.reads = (monthcheck_inputs){.bank = view_status_read_book(view), .months = view_status_read_months(view),
                                        .recon = view_status_read_matches(view), .fiscal = view_status_read_fiscal(view),
                                        .ledger = view_status_read_ledger(view), .invoices = view_status_read_invoices(view),
                                        .sales = view_status_read_sales(view), .venue = view_status_read_venue(view)};
    if (scratch != NULL && scratch_bytes == sizeof(view_status_scratch)) subject.scratch = scratch;
    plan = view_status_plan_for(&subject, tail_bytes);
    if (plan.silent != 0u) return;
    if (plan.needs_list != 0u) view_status_collect(&subject);
    if (plan.fill == view_status_fill_status && subject.listed == 0u) plan.is_error = 1;
    view_status_reply(&subject, plan, event->call.ticket.conn, out);
}

void view_status_fill_text(rows *builder, const void *subject) {
    const view_status_subject *held = subject;
    rows_begin(builder, VIEW_STATUS_SHAPE_TEXT);
    rows_text(builder, VIEW_STATUS_KEY_TEXT, held->text);
    rows_literal(builder, "\n");
}

void view_status_fill_broken(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, VIEW_STATUS_SHAPE_TEXT);
    rows_literal(builder, "the month-end tools are not available.\n");
}
