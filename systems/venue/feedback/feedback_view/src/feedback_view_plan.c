#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/feedback/feedback_view/src/feedback_view_glue.h"

enum { FEEDBACK_VIEW_WORDS = FEEDBACK_WORD_WITHDRAWN + 1 };

static const rows_fill_fn feedback_view_writes[FEEDBACK_TOOL_COUNT] = {
    [FEEDBACK_TOOL_REQUEST_FEATURE] = feedback_view_fill_added,
    [FEEDBACK_TOOL_REPORT_BUG] = feedback_view_fill_added,
    [FEEDBACK_TOOL_COMMENT_ON_REQUEST] = feedback_view_fill_commented,
    [FEEDBACK_TOOL_EDIT_REQUEST] = feedback_view_fill_edited,
    [FEEDBACK_TOOL_WITHDRAW_REQUEST] = feedback_view_fill_withdrawn,
    [FEEDBACK_TOOL_SET_REQUEST_STATUS] = feedback_view_fill_moved,
};

feedback_view_plan feedback_view_broken(void) {
    return (feedback_view_plan){.fill = feedback_view_fill_broken, .is_error = 1};
}

feedback_view_plan feedback_view_plan_refusal(const feedback_view_subject *subject) {
    const feedback_answered *event = subject->answered;
    if (event->reason == 0) {
        if (subject->text.len == 0) return feedback_view_broken();
        return (feedback_view_plan){.fill = feedback_view_fill_bad_arguments, .is_error = 1};
    }
    if (event->reason == FEEDBACK_REJECT_NOBODY) return (feedback_view_plan){.fill = feedback_view_fill_nobody, .is_error = 1};
    return (feedback_view_plan){.fill = feedback_view_fill_refused, .is_error = 1};
}

static bool feedback_view_partial(const feedback_answered *event) {
    uint16_t tool = event->call.ticket.tool;
    bool text_tool = tool == FEEDBACK_TOOL_REQUEST_FEATURE || tool == FEEDBACK_TOOL_REPORT_BUG ||
                     tool == FEEDBACK_TOOL_COMMENT_ON_REQUEST || tool == FEEDBACK_TOOL_EDIT_REQUEST;
    return text_tool && event->missing != 0;
}

feedback_view_plan feedback_view_plan_write(const feedback_view_subject *subject) {
    const feedback_answered *event = subject->answered;
    uint8_t edits = 0;
    if (event->outcome == FEEDBACK_OUTCOME_REFUSED) return feedback_view_plan_refusal(subject);
    if (event->outcome != FEEDBACK_OUTCOME_CHANGED || requests_get(subject->book, event->request) == NULL) {
        return feedback_view_broken();
    }
    if (event->call.ticket.tool == FEEDBACK_TOOL_EDIT_REQUEST && !feedback_view_edit_bits(subject, &edits)) {
        return feedback_view_broken();
    }
    return (feedback_view_plan){.fill = feedback_view_writes[event->call.ticket.tool], .is_error = feedback_view_partial(event)};
}

static bool feedback_view_list_shape(const feedback_answered *event) {
    if (event->word >= FEEDBACK_VIEW_WORDS || event->kind > FEEDBACK_KIND_BUG || event->mine > 1u) return false;
    return event->mine == 0 || event->call.ticket.person != 0;
}

static feedback_view_plan feedback_view_plan_list(const feedback_view_subject *subject) {
    size_t total;
    if (!feedback_view_list_shape(subject->answered)) return feedback_view_broken();
    total = feedback_view_list_total(subject);
    if (subject->answered->position > (total > 0 ? total - 1 : 0)) {
        return (feedback_view_plan){.fill = feedback_view_fill_offset, .is_error = 1};
    }
    return (feedback_view_plan){.fill = feedback_view_fill_list};
}

static feedback_view_plan feedback_view_plan_get(const feedback_view_subject *subject) {
    if (requests_get(subject->book, subject->answered->request) == NULL) return feedback_view_broken();
    if (subject->answered->position > feedback_view_comments_highest(subject)) {
        return (feedback_view_plan){.fill = feedback_view_fill_comments_from, .is_error = 1};
    }
    return (feedback_view_plan){.fill = feedback_view_fill_get};
}

feedback_view_plan feedback_view_plan_read(const feedback_view_subject *subject) {
    if (subject->answered->outcome != FEEDBACK_OUTCOME_READ) return feedback_view_broken();
    if (subject->answered->call.ticket.tool == FEEDBACK_TOOL_GET_REQUEST) return feedback_view_plan_get(subject);
    return feedback_view_plan_list(subject);
}

feedback_view_plan feedback_view_plan_for(const feedback_view_subject *subject, uint32_t tail_bytes) {
    const feedback_answered *event = subject->answered;
    if (event->text_bytes != tail_bytes || event->call.ticket.tool >= FEEDBACK_TOOL_COUNT) return feedback_view_broken();
    if (subject->book == NULL || subject->people == NULL) return feedback_view_broken();
    if (event->outcome == FEEDBACK_OUTCOME_BAD_ARGUMENTS) {
        return (feedback_view_plan){.fill = feedback_view_fill_bad_arguments, .is_error = 1};
    }
    if (event->call.ticket.tool == FEEDBACK_TOOL_LIST_REQUESTS || event->call.ticket.tool == FEEDBACK_TOOL_GET_REQUEST) {
        return feedback_view_plan_read(subject);
    }
    return feedback_view_plan_write(subject);
}
