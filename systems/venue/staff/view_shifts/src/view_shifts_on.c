#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/staff/view_shifts/src/view_shifts_glue.h"

static const rows_fill_fn view_shifts_fills[VIEW_SHIFTS_TOOLS][STAFF_OUTCOME_BAD_ARGUMENTS + 1] = {
    [STAFF_TOOL_LIST_SHIFTS] = {[STAFF_OUTCOME_READ] = view_shifts_fill_list},
    [STAFF_TOOL_MY_SHIFTS] = {[STAFF_OUTCOME_READ] = view_shifts_fill_mine},
    [STAFF_TOOL_ASSIGN_SHIFT] = {[STAFF_OUTCOME_CHANGED] = view_shifts_fill_assign,
                                 [STAFF_OUTCOME_UNCHANGED] = view_shifts_fill_assign,
                                 [STAFF_OUTCOME_REFUSED] = view_shifts_fill_refused},
    [STAFF_TOOL_UNASSIGN_SHIFT] = {[STAFF_OUTCOME_CHANGED] = view_shifts_fill_unassign,
                                   [STAFF_OUTCOME_UNCHANGED] = view_shifts_fill_unassign,
                                   [STAFF_OUTCOME_REFUSED] = view_shifts_fill_refused},
    [STAFF_TOOL_ADD_SHIFT] = {[STAFF_OUTCOME_CHANGED] = view_shifts_fill_add,
                              [STAFF_OUTCOME_REFUSED] = view_shifts_fill_refused},
    [STAFF_TOOL_REMOVE_SHIFT] = {[STAFF_OUTCOME_CHANGED] = view_shifts_fill_remove,
                                 [STAFF_OUTCOME_REFUSED] = view_shifts_fill_refused},
    [STAFF_TOOL_LIST_DEFAULT_SHIFTS] = {[STAFF_OUTCOME_READ] = view_shifts_fill_list_defaults},
    [STAFF_TOOL_SET_DEFAULT_SHIFTS] = {[STAFF_OUTCOME_CHANGED] = view_shifts_fill_set_defaults,
                                       [STAFF_OUTCOME_UNCHANGED] = view_shifts_fill_set_defaults,
                                       [STAFF_OUTCOME_REFUSED] = view_shifts_fill_refused},
    [STAFF_TOOL_LIST_POSITIONS] = {[STAFF_OUTCOME_READ] = view_shifts_fill_list_positions},
    [STAFF_TOOL_SET_POSITION] = {[STAFF_OUTCOME_CHANGED] = view_shifts_fill_set_position,
                                 [STAFF_OUTCOME_UNCHANGED] = view_shifts_fill_set_position,
                                 [STAFF_OUTCOME_REFUSED] = view_shifts_fill_refused},
};

static view_shifts_plan view_shifts_broken(void) {
    return (view_shifts_plan){.fill = view_shifts_fill_broken, .is_error = 1};
}

static bool view_shifts_nights_hold(const staff_answered_shifts *event) {
    int64_t first = event->from_night;
    int64_t last = event->to_night;
    if (first < 0 || last < 0 || first > VIEW_SHIFTS_NIGHT_MAX || last > VIEW_SHIFTS_NIGHT_MAX) return false;
    if (event->target == STAFF_TARGET_NIGHT) return first == last;
    return last >= first && last - first < VIEW_SHIFTS_RANGE_NIGHTS;
}

static bool view_shifts_list_holds(const view_shifts_subject *subject) {
    const staff_answered_shifts *event = subject->answered;
    shifts_reader reader = view_shifts_reader(subject);
    shifts_event found;
    if (event->target > STAFF_TARGET_LAST) return false;
    if (event->target == STAFF_TARGET_EVENT) {
        return event->person == 0 && shifts_event_of(&reader, event->event, &found);
    }
    if (event->target == STAFF_TARGET_NONE) return true;
    return view_shifts_nights_hold(event);
}

static bool view_shifts_arguments_hold(const view_shifts_subject *subject) {
    const staff_answered_shifts *event = subject->answered;
    if (event->outcome == STAFF_OUTCOME_REFUSED) return true;
    switch (event->call.ticket.tool) {
        case STAFF_TOOL_LIST_SHIFTS: return view_shifts_list_holds(subject);
        case STAFF_TOOL_MY_SHIFTS: return event->call.ticket.person != 0;
        case STAFF_TOOL_LIST_DEFAULT_SHIFTS: return event->target <= STAFF_TARGET_LAST;
        case STAFF_TOOL_SET_POSITION: return shifts_position_of(subject->roster, event->position) != NULL;
        default: return true;
    }
}

static bool view_shifts_state_holds(const view_shifts_subject *subject) {
    return subject->roster != NULL && subject->calendar != NULL && subject->people != NULL && subject->scratch != NULL;
}

view_shifts_plan view_shifts_plan_for(const view_shifts_subject *subject, uint32_t tail_bytes) {
    const staff_answered_shifts *event = subject->answered;
    rows_fill_fn fill;
    if (event->text_bytes != tail_bytes || event->call.ticket.tool >= VIEW_SHIFTS_TOOLS) return view_shifts_broken();
    if (!view_shifts_state_holds(subject) || event->outcome > STAFF_OUTCOME_BAD_ARGUMENTS) return view_shifts_broken();
    if (event->outcome == STAFF_OUTCOME_BAD_ARGUMENTS && tail_bytes > 0u) {
        return (view_shifts_plan){.fill = view_shifts_fill_bad_arguments, .is_error = 1};
    }
    fill = view_shifts_fills[event->call.ticket.tool][event->outcome];
    if (fill == NULL || !view_shifts_arguments_hold(subject)) return view_shifts_broken();
    return (view_shifts_plan){.fill = fill, .is_error = event->outcome == STAFF_OUTCOME_REFUSED ? 1u : 0u};
}

shifts_reader view_shifts_reader(const view_shifts_subject *subject) {
    shifts_reader reader = {.roster = subject->roster, .calendar = subject->calendar};
    return reader;
}

int64_t view_shifts_seconds_of(int64_t time_us) {
    const int64_t microseconds = 1000000;
    if (time_us == INT64_MIN) return 0;
    return time_us / microseconds;
}

static view_shifts_subject view_shifts_subject_of(const ev_view *view, const ev_head *head, const staff_answered_shifts *event,
                                                  ev_out *out) {
    uint32_t tail_bytes = 0;
    uint32_t scratch_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    void *scratch = ev_scratch(out, &scratch_bytes);
    view_shifts_subject subject = {.answered = event, .roster = view_shifts_read_roster(view),
                                   .calendar = view_shifts_read_calendar(view), .people = view_shifts_read_people(view),
                                   .text = {.ptr = (const char *)tail, .len = tail_bytes},
                                   .now_utc = view_shifts_seconds_of(head->time_us)};
    if (scratch != NULL && scratch_bytes == sizeof(view_shifts_scratch)) subject.scratch = scratch;
    return subject;
}

void view_shifts_on_answered(const ev_view *view, const ev_head *head, const staff_answered_shifts *event, ev_out *out) {
    view_shifts_subject subject = view_shifts_subject_of(view, head, event, out);
    view_shifts_plan plan = view_shifts_plan_for(&subject, (uint32_t)subject.text.len);
    rows_reply reply = {.fill = plan.fill, .subject = &subject, .is_error = plan.is_error};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, event->call.ticket.conn, &fixed);
    unsigned char *reply_tail = view_shifts_emit_call_reply(out, &fixed, bytes);
    if (reply_tail == NULL) return;
    if (bytes > 0u) rows_fill(&reply, reply_tail, bytes);
    ev_commit(out);
}
