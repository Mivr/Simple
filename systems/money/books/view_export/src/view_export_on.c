#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/view_export/src/view_export_glue.h"

static const view_export_part view_export_parts[] = {view_export_files, view_export_bank, view_export_fiscal,
                                                     view_export_purchases, view_export_cash};

static view_export_plan view_export_broken(void) {
    return (view_export_plan){.fill = view_export_fill_broken, .is_error = 1};
}

static bool view_export_readable(const view_export_inputs *reads) {
    bool books = reads->months != NULL && reads->book != NULL && reads->matches != NULL && reads->fiscal != NULL;
    bool money = reads->ledger != NULL && reads->invoices != NULL && reads->sales != NULL && reads->venue != NULL;
    return books && money && reads->scratch != NULL;
}

static bool view_export_month_ok(int32_t day) {
    return day >= BOOKS_DAY_MIN && day <= BOOKS_DAY_MAX && eutime_month_first(day) == day;
}

static view_export_plan view_export_text_plan(uint32_t tail_bytes) {
    if (tail_bytes == 0u) return view_export_broken();
    return (view_export_plan){.fill = view_export_fill_text, .is_error = 1};
}

static view_export_plan view_export_answer_plan(const view_export_subject *subject) {
    const books_answered *answered = subject->answered;
    bool part = answered->part >= BOOKS_PART_MANIFEST && answered->part <= BOOKS_PART_CASH;
    if (!view_export_month_ok(answered->month_day)) return view_export_broken();
    if (answered->outcome == BOOKS_OUTCOME_REFUSED && answered->reason == BOOKS_MONTHEND_REJECT_NOT_CLOSED) {
        return (view_export_plan){.fill = view_export_fill_refused, .is_error = 1};
    }
    if (answered->outcome != BOOKS_OUTCOME_READ || !part) return view_export_broken();
    if (!monthend_month_closed(subject->reads.months, answered->month_day)) return view_export_broken();
    return (view_export_plan){.fill = view_export_fill_export};
}

view_export_plan view_export_plan_for(const view_export_subject *subject, uint32_t tail_bytes) {
    const books_answered *answered = subject->answered;
    bool text = answered->outcome == BOOKS_OUTCOME_BAD_ARGUMENTS || answered->outcome == BOOKS_OUTCOME_BROKEN;
    if (answered->call.ticket.tool != VIEW_EXPORT_TOOL) return (view_export_plan){.silent = 1};
    if (answered->text_bytes != tail_bytes) return view_export_broken();
    if (text) return view_export_text_plan(tail_bytes);
    if (tail_bytes != 0u || !view_export_readable(&subject->reads)) return view_export_broken();
    return view_export_answer_plan(subject);
}

void view_export_fill_text(rows *builder, const void *subject) {
    const view_export_subject *held = subject;
    rows_begin(builder, VIEW_EXPORT_SHAPE_TEXT);
    rows_text(builder, VIEW_EXPORT_KEY_TEXT, held->text);
    rows_literal(builder, "\n");
}

void view_export_fill_broken(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, VIEW_EXPORT_SHAPE_TEXT);
    rows_literal(builder, "the month-end tools are not available.\n");
}

void view_export_fill_refused(rows *builder, const void *subject) {
    const view_export_subject *held = subject;
    rows_begin(builder, VIEW_EXPORT_SHAPE_LINE);
    rows_literal(builder, "Refused: ");
    words_put_month(builder, VIEW_EXPORT_KEY_DATE, held->answered->month_day);
    rows_literal(builder, " is not closed; close it first.\n");
}

void view_export_fill_export(rows *builder, const void *subject) {
    const view_export_subject *held = subject;
    const books_answered *answered = held->answered;
    view_export_csv csv;
    if (answered->part == BOOKS_PART_MANIFEST) {
        view_export_manifest(builder, &held->reads, answered->month_day);
        return;
    }
    view_export_csv_start(&csv, builder, &held->reads, answered->month_day);
    csv.offset = answered->offset;
    view_export_parts[answered->part - BOOKS_PART_FILES](&csv);
    view_export_csv_finish(&csv);
}

static void view_export_reply(const view_export_subject *subject, view_export_plan plan, ev_out *out) {
    rows_reply reply = {.fill = plan.fill, .subject = subject, .is_error = plan.is_error};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, subject->answered->call.ticket.conn, &fixed);
    unsigned char *tail = view_export_emit_call_reply(out, &fixed, bytes);
    if (tail == NULL) return;
    if (bytes > 0u) rows_fill(&reply, tail, bytes);
    ev_commit(out);
}

static view_export_inputs view_export_reads_of(const ev_view *view, ev_out *out) {
    uint32_t scratch_bytes = 0;
    void *scratch = ev_scratch(out, &scratch_bytes);
    view_export_inputs reads = {.months = view_export_read_months(view), .book = view_export_read_book(view),
                                .matches = view_export_read_matches(view), .fiscal = view_export_read_fiscal(view),
                                .ledger = view_export_read_ledger(view), .invoices = view_export_read_invoices(view),
                                .sales = view_export_read_sales(view), .venue = view_export_read_venue(view)};
    if (scratch != NULL && scratch_bytes == sizeof(view_export_scratch)) reads.scratch = scratch;
    return reads;
}

void view_export_on_answered(const ev_view *view, const ev_head *head, const books_answered *event, ev_out *out) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    view_export_subject subject = {.answered = event, .text = {.ptr = (const char *)tail, .len = tail_bytes}};
    view_export_plan plan;
    (void)head;
    subject.reads = view_export_reads_of(view, out);
    plan = view_export_plan_for(&subject, tail_bytes);
    if (plan.silent != 0u) return;
    view_export_reply(&subject, plan, out);
}
