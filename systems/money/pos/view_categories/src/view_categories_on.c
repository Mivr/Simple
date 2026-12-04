#include <stdbool.h>
#include <stdint.h>

#include "systems/money/pos/view_categories/src/view_categories_glue.h"

static const rows_fill_fn view_categories_fills[POS_TOOL_REMOVE_CATEGORY + 1][POS_OUTCOME_NOT_REMOVABLE + 1] = {
    [POS_TOOL_LIST_CATEGORIES] = {[POS_OUTCOME_READ] = view_categories_fill_list},
    [POS_TOOL_ADD_CATEGORY] = {[POS_OUTCOME_CHANGED] = view_categories_fill_changed,
                               [POS_OUTCOME_REFUSED] = view_categories_fill_refused},
    [POS_TOOL_UPDATE_CATEGORY] = {[POS_OUTCOME_CHANGED] = view_categories_fill_changed,
                                  [POS_OUTCOME_UNCHANGED] = view_categories_fill_unchanged,
                                  [POS_OUTCOME_REFUSED] = view_categories_fill_refused},
    [POS_TOOL_REMOVE_CATEGORY] = {[POS_OUTCOME_DROPPED] = view_categories_fill_dropped,
                                  [POS_OUTCOME_REFUSED] = view_categories_fill_refused,
                                  [POS_OUTCOME_NOT_REMOVABLE] = view_categories_fill_not_removable},
};

static view_categories_plan view_categories_broken(void) {
    return (view_categories_plan){.fill = view_categories_fill_broken, .is_error = 1};
}

static bool view_categories_is_category_tool(uint16_t tool) {
    return tool == POS_TOOL_LIST_CATEGORIES || (tool >= POS_TOOL_ADD_CATEGORY && tool <= POS_TOOL_REMOVE_CATEGORY);
}

static bool view_categories_arguments_hold(const view_categories_subject *subject) {
    const pos_answered_categories *answered = subject->answered;
    items_category_info info;
    if (answered->outcome != POS_OUTCOME_NOT_REMOVABLE) return true;
    if (answered->reason < POS_REMOVE_GONE || answered->reason > POS_REMOVE_HOLDING) return false;
    return items_category_describe(subject->menu, answered->group, &info);
}

static view_categories_plan view_categories_text_plan(uint32_t tail_bytes) {
    if (tail_bytes == 0u) return view_categories_broken();
    return (view_categories_plan){.fill = view_categories_fill_text, .is_error = 1};
}

static view_categories_plan view_categories_read_plan(const view_categories_subject *subject, uint32_t tail_bytes) {
    const pos_answered_categories *answered = subject->answered;
    rows_fill_fn fill;
    bool is_error = answered->outcome == POS_OUTCOME_REFUSED || answered->outcome == POS_OUTCOME_NOT_REMOVABLE;
    if (subject->menu == NULL || subject->scratch == NULL || tail_bytes != 0u) return view_categories_broken();
    fill = view_categories_fills[answered->call.ticket.tool][answered->outcome];
    if (fill == NULL || !view_categories_arguments_hold(subject)) return view_categories_broken();
    return (view_categories_plan){.fill = fill, .is_error = is_error ? 1u : 0u};
}

view_categories_plan view_categories_plan_for(const view_categories_subject *subject, uint32_t tail_bytes) {
    const pos_answered_categories *answered = subject->answered;
    if (answered->text_bytes != tail_bytes || !view_categories_is_category_tool(answered->call.ticket.tool)) {
        return view_categories_broken();
    }
    if (answered->outcome > POS_OUTCOME_NOT_REMOVABLE) return view_categories_broken();
    if (answered->outcome == POS_OUTCOME_BAD_ARGUMENTS || answered->outcome == POS_OUTCOME_BROKEN) {
        return view_categories_text_plan(tail_bytes);
    }
    return view_categories_read_plan(subject, tail_bytes);
}

static view_categories_subject view_categories_subject_of(const ev_view *view, const pos_answered_categories *event, ev_out *out) {
    uint32_t tail_bytes = 0;
    uint32_t scratch_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    void *scratch = ev_scratch(out, &scratch_bytes);
    view_categories_subject subject = {.answered = event, .menu = view_categories_read_menu(view),
                                       .text = {.ptr = (const char *)tail, .len = tail_bytes}};
    if (scratch != NULL && scratch_bytes == sizeof(view_categories_scratch)) subject.scratch = scratch;
    return subject;
}

void view_categories_on_answered(const ev_view *view, const ev_head *head, const pos_answered_categories *event, ev_out *out) {
    view_categories_subject subject = view_categories_subject_of(view, event, out);
    view_categories_plan plan = view_categories_plan_for(&subject, (uint32_t)subject.text.len);
    rows_reply reply = {.fill = plan.fill, .subject = &subject, .is_error = plan.is_error};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, event->call.ticket.conn, &fixed);
    unsigned char *reply_tail = view_categories_emit_call_reply(out, &fixed, bytes);
    (void)head;
    if (reply_tail == NULL) return;
    if (bytes > 0u) rows_fill(&reply, reply_tail, bytes);
    ev_commit(out);
}
