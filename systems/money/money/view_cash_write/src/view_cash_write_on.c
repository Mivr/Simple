#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/view_cash_write/src/view_cash_write_glue.h"

static const rows_fill_fn view_cash_write_changed[VIEW_CASH_WRITE_TOOLS] = {
    [MONEY_TOOL_ADD_CASH_ENTRY] = view_cash_write_fill_added,
    [MONEY_TOOL_VOID_CASH_ENTRY] = view_cash_write_fill_voided,
    [MONEY_TOOL_RECORD_CASH_COUNT] = view_cash_write_fill_recorded,
    [MONEY_TOOL_BOOK_TILL_CASH] = view_cash_write_fill_booked,
};

static const rows_fill_fn view_cash_write_refused[VIEW_CASH_WRITE_TOOLS] = {
    [MONEY_TOOL_ADD_CASH_ENTRY] = view_cash_write_fill_refused_add,
    [MONEY_TOOL_VOID_CASH_ENTRY] = view_cash_write_fill_refused_void,
    [MONEY_TOOL_RECORD_CASH_COUNT] = view_cash_write_fill_refused_count,
    [MONEY_TOOL_BOOK_TILL_CASH] = view_cash_write_fill_refused_add,
};

static view_cash_write_plan view_cash_write_broken(void) {
    return (view_cash_write_plan){.fill = view_cash_write_fill_broken, .is_error = 1};
}

static bool view_cash_write_state_holds(const view_cash_write_subject *subject) {
    return subject->ledger != NULL && subject->sales != NULL && subject->venue != NULL && subject->scratch != NULL;
}

static view_cash_write_plan view_cash_write_changed_plan(const view_cash_write_subject *subject, uint16_t tool) {
    const money_answered_cash_write *answered = subject->answered;
    money_ledger_shared_count_view view;
    bool held = tool == MONEY_TOOL_RECORD_CASH_COUNT
                    ? money_ledger_shared_count_view_of(subject->ledger, answered->subject, &view)
                    : money_ledger_shared_entry(subject->ledger, answered->subject) != NULL;
    if (!held) return view_cash_write_broken();
    return (view_cash_write_plan){.fill = view_cash_write_changed[tool], .is_error = 0};
}

static view_cash_write_plan view_cash_write_not_booked_plan(const money_answered_cash_write *answered, uint16_t tool,
                                                            uint32_t tail_bytes) {
    bool plain = answered->reason == MONEY_TILL_NO_RECEIPTS || answered->reason == MONEY_TILL_NO_CASH;
    if (tool != MONEY_TOOL_BOOK_TILL_CASH || tail_bytes == 0u) return view_cash_write_broken();
    if (answered->reason < MONEY_TILL_NO_RECEIPTS || answered->reason > MONEY_TILL_TOO_MUCH) return view_cash_write_broken();
    return (view_cash_write_plan){.fill = view_cash_write_fill_text, .is_error = plain ? 0u : 1u};
}

static view_cash_write_plan view_cash_write_outcome_plan(const view_cash_write_subject *subject, uint16_t tool,
                                                         uint32_t tail_bytes) {
    switch (subject->answered->outcome) {
        case MONEY_WRITE_CHANGED: return view_cash_write_changed_plan(subject, tool);
        case MONEY_WRITE_REFUSED: return (view_cash_write_plan){.fill = view_cash_write_refused[tool], .is_error = 1};
        case MONEY_WRITE_NOT_BOOKED: return view_cash_write_not_booked_plan(subject->answered, tool, tail_bytes);
        case MONEY_WRITE_BAD_ARGUMENTS:
        case MONEY_WRITE_BROKEN:
            if (tail_bytes == 0u) return view_cash_write_broken();
            return (view_cash_write_plan){.fill = view_cash_write_fill_text, .is_error = 1};
        default: return view_cash_write_broken();
    }
}

view_cash_write_plan view_cash_write_plan_for(const view_cash_write_subject *subject) {
    uint16_t tool = subject->answered->call.ticket.tool;
    uint32_t tail_bytes = (uint32_t)subject->text.len;
    if (subject->answered->text_bytes != tail_bytes || tool < VIEW_CASH_WRITE_FIRST_TOOL || tool >= VIEW_CASH_WRITE_TOOLS) {
        return view_cash_write_broken();
    }
    if (!view_cash_write_state_holds(subject)) return view_cash_write_broken();
    return view_cash_write_outcome_plan(subject, tool, tail_bytes);
}


static view_cash_write_subject view_cash_write_subject_of(const ev_view *view, const money_answered_cash_write *event,
                                                          ev_out *out) {
    uint32_t tail_bytes = 0;
    uint32_t scratch_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    void *scratch = ev_scratch(out, &scratch_bytes);
    view_cash_write_subject subject = {.answered = event, .ledger = view_cash_write_read_ledger_shared(view),
                                       .sales = view_cash_write_read_sales_shared(view),
                                       .venue = view_cash_write_read_venue(view),
                                       .text = {.ptr = (const char *)tail, .len = tail_bytes}};
    if (scratch != NULL && scratch_bytes == sizeof(view_cash_write_scratch)) subject.scratch = scratch;
    return subject;
}

void view_cash_write_on_answered_cash_write(const ev_view *view, const ev_head *head,
                                            const money_answered_cash_write *event, ev_out *out) {
    view_cash_write_subject subject = view_cash_write_subject_of(view, event, out);
    view_cash_write_plan plan = view_cash_write_plan_for(&subject);
    rows_reply reply = {.fill = plan.fill, .subject = &subject, .is_error = plan.is_error};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, event->call.ticket.conn, &fixed);
    unsigned char *reply_tail = view_cash_write_emit_call_reply(out, &fixed, bytes);
    (void)head;
    if (reply_tail == NULL) return;
    if (bytes > 0u) rows_fill(&reply, reply_tail, bytes);
    ev_commit(out);
}
