#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/view_devices/src/view_devices_glue.h"

static view_devices_plan view_devices_broken(void) {
    return (view_devices_plan){.fill = view_devices_fill_broken, .is_error = 1};
}

static view_devices_plan view_devices_silence(void) {
    return (view_devices_plan){.silent = 1};
}

static bool view_devices_owns(uint16_t tool) {
    return tool >= VIEW_DEVICES_FIRST_TOOL && tool <= VIEW_DEVICES_LAST_TOOL;
}

static bool view_devices_readable(const view_devices_subject *subject) {
    const view_devices_inputs *reads = &subject->reads;
    return reads->fiscal != NULL && reads->months != NULL && reads->sales != NULL;
}

static bool view_devices_written(uint8_t outcome) {
    return outcome == BOOKS_OUTCOME_DONE || outcome == BOOKS_OUTCOME_UNCHANGED || outcome == BOOKS_OUTCOME_REFUSED;
}

static view_devices_plan view_devices_text_plan(uint32_t tail_bytes) {
    if (tail_bytes == 0u) return view_devices_broken();
    return (view_devices_plan){.fill = view_devices_fill_text, .is_error = 1};
}

static view_devices_plan view_devices_read_plan(const books_answered *answered, uint32_t tail_bytes) {
    bool listing = answered->call.ticket.tool == VIEW_DEVICES_TOOL_LIST;
    if (answered->outcome != BOOKS_OUTCOME_READ || tail_bytes != 0u) return view_devices_broken();
    if (answered->month_day < 0 || answered->month_day > BOOKS_DAY_MAX) return view_devices_broken();
    return (view_devices_plan){.fill = listing ? view_devices_fill_list : view_devices_fill_month};
}

static view_devices_plan view_devices_set_plan(const books_answered *answered, uint32_t tail_bytes) {
    bool refused = answered->outcome == BOOKS_OUTCOME_REFUSED;
    bool named = answered->refusal == VIEW_DEVICES_REFUSAL_LABEL_TAKEN || answered->refusal == VIEW_DEVICES_REFUSAL_SERIAL_TAKEN;
    if (!view_devices_written(answered->outcome)) return view_devices_broken();
    if (refused && named && tail_bytes != 0u) return (view_devices_plan){.fill = view_devices_fill_set, .is_error = 1};
    if (tail_bytes != 0u || (refused && answered->refusal != 0u)) return view_devices_broken();
    return (view_devices_plan){.fill = view_devices_fill_set, .is_error = refused ? 1u : 0u};
}

static view_devices_plan view_devices_report_plan(const books_answered *answered, uint32_t tail_bytes) {
    bool refused = answered->outcome == BOOKS_OUTCOME_REFUSED;
    bool printed = answered->refusal == VIEW_DEVICES_REFUSAL_PRINTED_ONLY;
    if (!view_devices_written(answered->outcome) || tail_bytes != 0u) return view_devices_broken();
    if (answered->refusal != 0u && !(refused && printed)) return view_devices_broken();
    return (view_devices_plan){.fill = view_devices_fill_report, .is_error = refused ? 1u : 0u};
}

static view_devices_plan view_devices_tool_plan(const books_answered *answered, uint32_t tail_bytes) {
    uint16_t tool = answered->call.ticket.tool;
    if (tool == VIEW_DEVICES_TOOL_SET) return view_devices_set_plan(answered, tail_bytes);
    if (tool == VIEW_DEVICES_TOOL_REPORT) return view_devices_report_plan(answered, tail_bytes);
    return view_devices_read_plan(answered, tail_bytes);
}

view_devices_plan view_devices_plan_for(const view_devices_subject *subject, uint32_t tail_bytes) {
    const books_answered *answered = subject->answered;
    bool text = answered->outcome == BOOKS_OUTCOME_BAD_ARGUMENTS || answered->outcome == BOOKS_OUTCOME_BROKEN;
    if (!view_devices_owns(answered->call.ticket.tool)) return view_devices_silence();
    if (answered->text_bytes != tail_bytes) return view_devices_broken();
    if (text) return view_devices_text_plan(tail_bytes);
    if (!view_devices_readable(subject)) return view_devices_broken();
    return view_devices_tool_plan(answered, tail_bytes);
}

static void view_devices_reply(const void *subject, view_devices_plan plan, uint64_t conn, ev_out *out) {
    rows_reply reply = {.fill = plan.fill, .subject = subject, .is_error = plan.is_error};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, conn, &fixed);
    unsigned char *tail = view_devices_emit_call_reply(out, &fixed, bytes);
    if (tail == NULL) return;
    if (bytes > 0u) rows_fill(&reply, tail, bytes);
    ev_commit(out);
}

void view_devices_on_answered(const ev_view *view, const ev_head *head, const books_answered *event, ev_out *out) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    view_devices_subject subject = {.answered = event, .text = {.ptr = (const char *)tail, .len = tail_bytes}};
    view_devices_plan plan;
    (void)head;
    subject.reads = (view_devices_inputs){.fiscal = view_devices_read_fiscal(view), .months = view_devices_read_months(view),
                                          .sales = view_devices_read_sales(view)};
    plan = view_devices_plan_for(&subject, tail_bytes);
    if (plan.silent != 0u) return;
    view_devices_reply(&subject, plan, event->call.ticket.conn, out);
}
