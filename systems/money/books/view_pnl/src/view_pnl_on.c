#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/view_pnl/src/view_pnl_glue.h"

static view_pnl_plan view_pnl_broken(void) {
    return (view_pnl_plan){.fill = view_pnl_fill_broken, .is_error = 1};
}

static view_pnl_plan view_pnl_silence(void) {
    return (view_pnl_plan){.silent = 1};
}

static bool view_pnl_owns(uint16_t tool) {
    return tool == VIEW_PNL_TOOL_CLASS || tool == VIEW_PNL_TOOL_PNL;
}

static bool view_pnl_readable(const view_pnl_subject *subject) {
    const view_pnl_inputs *reads = &subject->reads;
    bool books = reads->months != NULL && reads->book != NULL && reads->matches != NULL && reads->fiscal != NULL;
    bool money = reads->ledger != NULL && reads->invoices != NULL && reads->sales != NULL && reads->venue != NULL;
    return books && money && reads->bank != NULL && reads->scratch != NULL;
}

static view_pnl_plan view_pnl_text_plan(uint32_t tail_bytes) {
    if (tail_bytes == 0u) return view_pnl_broken();
    return (view_pnl_plan){.fill = view_pnl_fill_text, .is_error = 1};
}

static bool view_pnl_eik_ok(core_str_t text) {
    if (text.len != VIEW_PNL_EIK_SHORT && text.len != VIEW_PNL_EIK_LONG) return false;
    for (size_t place = 0; place < text.len; place++) {
        if (text.ptr[place] < '0' || text.ptr[place] > '9') return false;
    }
    return true;
}

static view_pnl_plan view_pnl_class_plan(const view_pnl_subject *subject) {
    const books_answered *answered = subject->answered;
    bool outcome = answered->outcome == BOOKS_OUTCOME_DONE || answered->outcome == BOOKS_OUTCOME_UNCHANGED ||
                   answered->outcome == BOOKS_OUTCOME_REFUSED;
    if (!outcome || !view_pnl_eik_ok(subject->text) || answered->supplier_class > BOOKS_CLASS_MAX) return view_pnl_broken();
    return (view_pnl_plan){.fill = view_pnl_fill_class, .is_error = answered->outcome == BOOKS_OUTCOME_REFUSED ? 1u : 0u};
}

static bool view_pnl_month_ok(int32_t day) {
    return day >= BOOKS_DAY_MIN && day <= BOOKS_DAY_MAX && eutime_month_first(day) == day;
}

static view_pnl_plan view_pnl_month_plan(const view_pnl_subject *subject, uint32_t tail_bytes) {
    const books_answered *answered = subject->answered;
    bool view = answered->view >= BOOKS_VIEW_ACCOUNTING && answered->view <= BOOKS_VIEW_BOTH;
    if (answered->outcome != BOOKS_OUTCOME_READ || tail_bytes != 0u || !view || !view_pnl_month_ok(answered->month_day)) {
        return view_pnl_broken();
    }
    return (view_pnl_plan){.fill = view_pnl_fill_pnl};
}

view_pnl_plan view_pnl_plan_for(const view_pnl_subject *subject, uint32_t tail_bytes) {
    const books_answered *answered = subject->answered;
    uint16_t tool = answered->call.ticket.tool;
    bool text = answered->outcome == BOOKS_OUTCOME_BAD_ARGUMENTS || answered->outcome == BOOKS_OUTCOME_BROKEN;
    if (!view_pnl_owns(tool)) return view_pnl_silence();
    if (answered->text_bytes != tail_bytes) return view_pnl_broken();
    if (text) return view_pnl_text_plan(tail_bytes);
    if (!view_pnl_readable(subject)) return view_pnl_broken();
    if (tool == VIEW_PNL_TOOL_CLASS) return view_pnl_class_plan(subject);
    return view_pnl_month_plan(subject, tail_bytes);
}

static void view_pnl_reply(const view_pnl_subject *subject, view_pnl_plan plan, ev_out *out) {
    rows_reply reply = {.fill = plan.fill, .subject = subject, .is_error = plan.is_error};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, subject->answered->call.ticket.conn, &fixed);
    unsigned char *tail = view_pnl_emit_call_reply(out, &fixed, bytes);
    if (tail == NULL) return;
    if (bytes > 0u) rows_fill(&reply, tail, bytes);
    ev_commit(out);
}

static view_pnl_inputs view_pnl_reads_of(const ev_view *view, ev_out *out) {
    uint32_t scratch_bytes = 0;
    void *scratch = ev_scratch(out, &scratch_bytes);
    view_pnl_inputs reads = {.months = view_pnl_read_months(view), .book = view_pnl_read_book(view),
                             .matches = view_pnl_read_matches(view), .fiscal = view_pnl_read_fiscal(view),
                             .ledger = view_pnl_read_ledger(view), .invoices = view_pnl_read_invoices(view),
                             .sales = view_pnl_read_sales(view), .venue = view_pnl_read_venue(view),
                             .bank = view_pnl_read_bank(view)};
    if (scratch != NULL && scratch_bytes == sizeof(view_pnl_scratch)) reads.scratch = scratch;
    return reads;
}

void view_pnl_on_answered(const ev_view *view, const ev_head *head, const books_answered *event, ev_out *out) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    view_pnl_subject subject = {.answered = event, .text = {.ptr = (const char *)tail, .len = tail_bytes}};
    view_pnl_plan plan;
    (void)head;
    subject.reads = view_pnl_reads_of(view, out);
    plan = view_pnl_plan_for(&subject, tail_bytes);
    if (plan.silent != 0u) return;
    if (plan.fill == view_pnl_fill_pnl) view_pnl_sums(&subject, event->month_day);
    view_pnl_reply(&subject, plan, out);
}
