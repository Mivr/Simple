#include <stdbool.h>
#include <stdint.h>

#include "systems/front/notify/notify_view/src/notify_view_glue.h"

notify_view_plan notify_view_plan_broken(void) {
    return (notify_view_plan){.fill = notify_view_fill_broken, .is_error = 1};
}

alerts_filter notify_view_filter(const notify_answered *answered) {
    alerts_filter filter = {.from_day = answered->from_day, .to_day = answered->to_day, .show = answered->show};
    return filter;
}

bool notify_view_filter_valid(const notify_answered *answered) {
    if (answered->show < NOTIFY_SHOW_OPEN || answered->show > NOTIFY_SHOW_ALL) return false;
    return answered->from_day <= answered->to_day;
}

static notify_view_plan notify_view_plan_list(const notify_view_subject *subject) {
    const notify_answered *event = subject->answered;
    if (event->outcome != NOTIFY_OUTCOME_READ || !notify_view_filter_valid(event)) return notify_view_plan_broken();
    return (notify_view_plan){.fill = notify_view_fill_list};
}

static notify_view_plan notify_view_plan_refusal(const notify_view_subject *subject) {
    if (subject->answered->reason != 0) return (notify_view_plan){.fill = notify_view_fill_refused, .is_error = 1};
    if (subject->text.len == 0) return notify_view_plan_broken();
    return (notify_view_plan){.fill = notify_view_fill_bad_arguments, .is_error = 1};
}

static notify_view_plan notify_view_plan_mark(const notify_view_subject *subject) {
    const notify_answered *event = subject->answered;
    if (event->outcome == NOTIFY_OUTCOME_REFUSED) return notify_view_plan_refusal(subject);
    if (alerts_get(subject->list, event->notification) == NULL) return notify_view_plan_broken();
    if (event->outcome == NOTIFY_OUTCOME_CHANGED) return (notify_view_plan){.fill = notify_view_fill_done};
    if (event->outcome == NOTIFY_OUTCOME_UNCHANGED) return (notify_view_plan){.fill = notify_view_fill_unchanged};
    return notify_view_plan_broken();
}

notify_view_plan notify_view_plan_for(const notify_view_subject *subject, uint32_t tail_bytes) {
    const notify_answered *event = subject->answered;
    if (event->text_bytes != tail_bytes || event->call.ticket.tool >= NOTIFY_VIEW_TOOL_COUNT) {
        return notify_view_plan_broken();
    }
    if (subject->text.ptr == NULL && tail_bytes > 0u) return notify_view_plan_broken();
    if (event->outcome == NOTIFY_OUTCOME_BAD_ARGUMENTS) {
        return (notify_view_plan){.fill = notify_view_fill_bad_arguments, .is_error = 1};
    }
    if (subject->list == NULL || subject->people == NULL) return notify_view_plan_broken();
    if (event->call.ticket.tool == NOTIFY_VIEW_TOOL_LIST_NOTIFICATIONS) return notify_view_plan_list(subject);
    return notify_view_plan_mark(subject);
}
