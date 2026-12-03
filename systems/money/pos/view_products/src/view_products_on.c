#include <stdbool.h>
#include <stdint.h>

#include "systems/money/pos/view_products/src/view_products_glue.h"

static const rows_fill_fn view_products_fills[POS_TOOL_GET_PRODUCT_CHANGE + 1][POS_OUTCOME_DROPPED + 1] = {
    [POS_TOOL_LIST_PRODUCTS] = {[POS_OUTCOME_READ] = view_products_fill_list},
    [POS_TOOL_ADD_PRODUCT] = {[POS_OUTCOME_CHANGED] = view_products_fill_changed,
                              [POS_OUTCOME_REFUSED] = view_products_fill_refused},
    [POS_TOOL_UPDATE_PRODUCT] = {[POS_OUTCOME_CHANGED] = view_products_fill_changed,
                                 [POS_OUTCOME_UNCHANGED] = view_products_fill_unchanged,
                                 [POS_OUTCOME_REFUSED] = view_products_fill_refused},
    [POS_TOOL_REMOVE_PRODUCT] = {[POS_OUTCOME_CHANGED] = view_products_fill_changed,
                                 [POS_OUTCOME_UNCHANGED] = view_products_fill_unchanged,
                                 [POS_OUTCOME_REFUSED] = view_products_fill_refused,
                                 [POS_OUTCOME_DROPPED] = view_products_fill_dropped},
    [POS_TOOL_RESTORE_PRODUCT] = {[POS_OUTCOME_CHANGED] = view_products_fill_changed,
                                  [POS_OUTCOME_UNCHANGED] = view_products_fill_unchanged,
                                  [POS_OUTCOME_REFUSED] = view_products_fill_refused},
    [POS_TOOL_GET_PRODUCT_CHANGE] = {[POS_OUTCOME_READ] = view_products_fill_change},
};

static view_products_plan view_products_broken(void) {
    return (view_products_plan){.fill = view_products_fill_broken, .is_error = 1};
}

static bool view_products_is_product_tool(uint16_t tool) {
    return tool <= POS_TOOL_GET_PRODUCT_CHANGE && tool != POS_TOOL_LIST_CATEGORIES;
}

static bool view_products_arguments_hold(const view_products_subject *subject) {
    const pos_answered_products *answered = subject->answered;
    items_view shown;
    if (answered->outcome != POS_OUTCOME_READ) return true;
    if (answered->call.ticket.tool == POS_TOOL_GET_PRODUCT_CHANGE) {
        return answered->key == 0u || items_item_view(subject->menu, answered->key, &shown);
    }
    return true;
}

static bool view_products_text_holds(const pos_answered_products *answered, uint32_t tail_bytes) {
    if (answered->call.ticket.tool == POS_TOOL_LIST_PRODUCTS) return true;
    return tail_bytes == 0u;
}

static view_products_plan view_products_text_plan(uint32_t tail_bytes) {
    if (tail_bytes == 0u) return view_products_broken();
    return (view_products_plan){.fill = view_products_fill_text, .is_error = 1};
}

static view_products_plan view_products_read_plan(const view_products_subject *subject, uint32_t tail_bytes) {
    const pos_answered_products *answered = subject->answered;
    rows_fill_fn fill;
    if (subject->menu == NULL || subject->scratch == NULL || !view_products_text_holds(answered, tail_bytes)) {
        return view_products_broken();
    }
    fill = view_products_fills[answered->call.ticket.tool][answered->outcome];
    if (fill == NULL || !view_products_arguments_hold(subject)) return view_products_broken();
    return (view_products_plan){.fill = fill, .is_error = answered->outcome == POS_OUTCOME_REFUSED ? 1u : 0u};
}

view_products_plan view_products_plan_for(const view_products_subject *subject, uint32_t tail_bytes) {
    const pos_answered_products *answered = subject->answered;
    if (answered->text_bytes != tail_bytes || !view_products_is_product_tool(answered->call.ticket.tool)) {
        return view_products_broken();
    }
    if (answered->outcome > POS_OUTCOME_DROPPED) return view_products_broken();
    if (answered->outcome == POS_OUTCOME_BAD_ARGUMENTS || answered->outcome == POS_OUTCOME_BROKEN) {
        return view_products_text_plan(tail_bytes);
    }
    return view_products_read_plan(subject, tail_bytes);
}

static view_products_subject view_products_subject_of(const ev_view *view, const pos_answered_products *event, ev_out *out) {
    uint32_t tail_bytes = 0;
    uint32_t scratch_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    void *scratch = ev_scratch(out, &scratch_bytes);
    view_products_subject subject = {.answered = event, .menu = view_products_read_menu(view),
                                     .text = {.ptr = (const char *)tail, .len = tail_bytes}};
    if (scratch != NULL && scratch_bytes == sizeof(view_products_scratch)) subject.scratch = scratch;
    return subject;
}

void view_products_on_answered(const ev_view *view, const ev_head *head, const pos_answered_products *event, ev_out *out) {
    view_products_subject subject = view_products_subject_of(view, event, out);
    view_products_plan plan = view_products_plan_for(&subject, (uint32_t)subject.text.len);
    rows_reply reply = {.fill = plan.fill, .subject = &subject, .is_error = plan.is_error};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, event->call.ticket.conn, &fixed);
    unsigned char *reply_tail = view_products_emit_call_reply(out, &fixed, bytes);
    (void)head;
    if (reply_tail == NULL) return;
    if (bytes > 0u) rows_fill(&reply, reply_tail, bytes);
    ev_commit(out);
}
