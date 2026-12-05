#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/invoices/view_list/src/view_list_glue.h"

static const rows_fill_fn view_list_fills[VIEW_LIST_TOOL_MARK + 1][INVOICES_OUTCOME_REFUSED + 1] = {
    [VIEW_LIST_TOOL_LIST] = {[INVOICES_OUTCOME_READ] = view_list_fill_list},
    [VIEW_LIST_TOOL_GET] = {[INVOICES_OUTCOME_READ] = view_list_fill_get},
    [VIEW_LIST_TOOL_CORRECT] = {[INVOICES_OUTCOME_DONE] = view_list_fill_correct,
                                [INVOICES_OUTCOME_REFUSED] = view_list_fill_correct_refused},
    [VIEW_LIST_TOOL_LINK] = {[INVOICES_OUTCOME_DONE] = view_list_fill_link, [INVOICES_OUTCOME_REFUSED] = view_list_fill_link_refused},
    [VIEW_LIST_TOOL_UNLINK] = {[INVOICES_OUTCOME_DONE] = view_list_fill_unlink,
                               [INVOICES_OUTCOME_REFUSED] = view_list_fill_unlink_refused},
    [VIEW_LIST_TOOL_MARK] = {[INVOICES_OUTCOME_DONE] = view_list_fill_mark, [INVOICES_OUTCOME_REFUSED] = view_list_fill_mark_refused},
};

static view_list_plan view_list_broken(void) {
    return (view_list_plan){.fill = view_list_fill_broken, .is_error = 1};
}

static bool view_list_bound(const view_list_subject *subject) {
    return subject->world.invoices != NULL && subject->world.ledger != NULL && subject->world.bank != NULL && subject->world.venue != NULL &&
           subject->scratch != NULL;
}

static view_list_plan view_list_arguments(const view_list_subject *subject) {
    const invoices_answered_list *answered = subject->answered;
    if (answered->text_bytes != subject->text.len || answered->supplier_bytes != 0u) return view_list_broken();
    if (answered->outcome == INVOICES_OUTCOME_BAD_ARGUMENTS && answered->text_bytes > 0u &&
        answered->text_bytes <= INVOICES_ANSWERED_TEXT_MAX) {
        return (view_list_plan){.fill = view_list_fill_bad_arguments, .is_error = 1};
    }
    return view_list_broken();
}

static view_list_plan view_list_known(const view_list_subject *subject) {
    const invoices_answered_list *answered = subject->answered;
    rows_fill_fn fill;
    if (answered->outcome > INVOICES_OUTCOME_REFUSED) return view_list_arguments(subject);
    fill = view_list_fills[answered->call.ticket.tool][answered->outcome];
    if (fill == NULL || !view_list_bound(subject) || !view_list_holds(subject)) return view_list_broken();
    return (view_list_plan){.fill = fill, .is_error = answered->outcome == INVOICES_OUTCOME_REFUSED ? 1u : 0u};
}

view_list_plan view_list_plan_for(const view_list_subject *subject, uint32_t tail_bytes) {
    const invoices_answered_list *answered = subject->answered;
    uint16_t tool = answered->call.ticket.tool;
    if (tool < VIEW_LIST_TOOL_LIST || tool > VIEW_LIST_TOOL_MARK) return view_list_broken();
    if ((uint64_t)answered->text_bytes + answered->supplier_bytes != tail_bytes) return view_list_broken();
    if (answered->outcome < INVOICES_OUTCOME_READ || answered->outcome == INVOICES_OUTCOME_BROKEN) return view_list_broken();
    return view_list_known(subject);
}

static int32_t view_list_today_of(int64_t seconds) {
    const int64_t last = (int64_t)INVOICES_LINES_LAST_DAY * INVOICES_LINES_SECONDS_PER_DAY;
    int64_t clamped = seconds < 0 ? 0 : (seconds > last ? last : seconds);
    return eutime_local_day(clamped, MONEY_INVOICES_UTC_OFFSET_S);
}

static view_list_subject view_list_subject_of(const ev_view *view, const ev_head *head, const invoices_answered_list *event,
                                              ev_out *out) {
    uint32_t tail_bytes = 0;
    uint32_t scratch_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    void *scratch = ev_scratch(out, &scratch_bytes);
    uint32_t text_bytes = event->text_bytes <= tail_bytes ? event->text_bytes : tail_bytes;
    const char *later = tail == NULL ? NULL : (const char *)tail + text_bytes;
    view_list_subject subject = {.answered = event,
                                 .world = {.invoices = view_list_read_invoices(view), .ledger = view_list_read_ledger(view),
                                           .bank = view_list_read_bank(view), .venue = view_list_read_venue(view)}};
    subject.world.today = view_list_today_of(invoices_lines_seconds_of(head->time_us));
    subject.text = (core_str_t){.ptr = (const char *)tail, .len = text_bytes};
    subject.supplier = (core_str_t){.ptr = later, .len = tail_bytes - text_bytes};
    if (scratch != NULL && scratch_bytes == sizeof(view_list_scratch)) subject.scratch = scratch;
    return subject;
}

void view_list_on_answered_list(const ev_view *view, const ev_head *head, const invoices_answered_list *event, ev_out *out) {
    view_list_subject subject = view_list_subject_of(view, head, event, out);
    view_list_plan plan = view_list_plan_for(&subject, (uint32_t)(subject.text.len + subject.supplier.len));
    rows_reply reply = {.fill = plan.fill, .subject = &subject, .is_error = plan.is_error};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, event->call.ticket.conn, &fixed);
    unsigned char *reply_tail = view_list_emit_call_reply(out, &fixed, bytes);
    if (reply_tail == NULL) return;
    if (bytes > 0u) rows_fill(&reply, reply_tail, bytes);
    ev_commit(out);
}
