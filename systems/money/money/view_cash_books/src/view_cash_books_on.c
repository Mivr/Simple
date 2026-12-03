#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/view_cash_books/src/view_cash_books_glue.h"

static const rows_fill_fn view_cash_books_fills[] = {
    view_cash_books_fill_list,
    view_cash_books_fill_balance,
    view_cash_books_fill_summary,
    view_cash_books_fill_counts,
};

static view_cash_books_plan view_cash_books_broken(void) {
    return (view_cash_books_plan){.fill = view_cash_books_fill_broken, .is_error = 1};
}

static bool view_cash_books_range_ok(const money_answered_cash_books *answered) {
    int64_t nights = (int64_t)answered->last_night - answered->first_night + 1;
    if (answered->first_night < 0 || answered->last_night > MONEY_NIGHT_MAX) return false;
    return nights >= 1 && nights <= VIEW_CASH_BOOKS_RANGE_NIGHTS;
}

static bool view_cash_books_query_ok(const money_answered_cash_books *answered) {
    uint16_t tool = answered->call.ticket.tool;
    if (tool == MONEY_TOOL_GET_CASH_BALANCE) return answered->night >= 0 && answered->night <= MONEY_NIGHT_MAX;
    if (!view_cash_books_range_ok(answered)) return false;
    if (tool != MONEY_TOOL_LIST_CASH_LEDGER) return true;
    return answered->kind <= MONEY_LEDGER_KINDS && answered->category <= MONEY_LEDGER_CATEGORIES &&
           answered->direction <= MONEY_LEDGER_OUT;
}

static bool view_cash_books_readable(const view_cash_books_subject *subject) {
    if (subject->ledger == NULL || subject->sales == NULL || subject->venue == NULL || subject->scratch == NULL) return false;
    return view_cash_books_query_ok(subject->answered);
}

static view_cash_books_plan view_cash_books_text_plan(const money_answered_cash_books *answered, uint32_t tail_bytes) {
    if (tail_bytes == 0) return view_cash_books_broken();
    if (answered->outcome == MONEY_BOOKS_BAD_ARGUMENTS) {
        return (view_cash_books_plan){.fill = view_cash_books_fill_bad_arguments, .is_error = 1};
    }
    return (view_cash_books_plan){.fill = view_cash_books_fill_internal, .is_error = 1};
}

view_cash_books_plan view_cash_books_plan_for(const view_cash_books_subject *subject, uint32_t tail_bytes) {
    const money_answered_cash_books *answered = subject->answered;
    uint16_t tool = answered->call.ticket.tool;
    if (answered->text_bytes != tail_bytes) return view_cash_books_broken();
    if (tool < VIEW_CASH_BOOKS_FIRST_TOOL || tool > VIEW_CASH_BOOKS_LAST_TOOL) return view_cash_books_broken();
    if (answered->outcome == MONEY_BOOKS_BAD_ARGUMENTS || answered->outcome == MONEY_BOOKS_BROKEN) {
        return view_cash_books_text_plan(answered, tail_bytes);
    }
    if (answered->outcome != MONEY_BOOKS_READ || tail_bytes != 0 || !view_cash_books_readable(subject)) {
        return view_cash_books_broken();
    }
    return (view_cash_books_plan){.fill = view_cash_books_fills[tool - VIEW_CASH_BOOKS_FIRST_TOOL]};
}

static view_cash_books_subject view_cash_books_subject_of(const ev_view *view, const money_answered_cash_books *event,
                                                          ev_out *out) {
    uint32_t tail_bytes = 0;
    uint32_t scratch_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    void *scratch = ev_scratch(out, &scratch_bytes);
    view_cash_books_subject subject = {
        .answered = event,
        .ledger = ev_view_state(view, VIEW_CASH_BOOKS_READ_LEDGER, sizeof(money_ledger_shared_ledger)),
        .sales = ev_view_state(view, VIEW_CASH_BOOKS_READ_SALES, sizeof(money_sales_shared_sales)),
        .venue = ev_view_state(view, VIEW_CASH_BOOKS_READ_VENUE, sizeof(money_venue_venue)),
        .text = {.ptr = (const char *)tail, .len = tail_bytes}};
    if (scratch != NULL && scratch_bytes == sizeof(view_cash_books_scratch)) subject.scratch = scratch;
    return subject;
}

void view_cash_books_on_answered(const ev_view *view, const ev_head *head, const money_answered_cash_books *event, ev_out *out) {
    view_cash_books_subject subject = view_cash_books_subject_of(view, event, out);
    view_cash_books_plan plan = view_cash_books_plan_for(&subject, (uint32_t)subject.text.len);
    rows_reply reply = {.fill = plan.fill, .subject = &subject, .is_error = plan.is_error};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, event->call.ticket.conn, &fixed);
    unsigned char *reply_tail = view_cash_books_emit_call_reply(out, &fixed, bytes);
    (void)head;
    if (reply_tail == NULL) return;
    if (bytes > 0u) rows_fill(&reply, reply_tail, bytes);
    ev_commit(out);
}
