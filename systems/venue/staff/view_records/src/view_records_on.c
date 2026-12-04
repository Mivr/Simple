#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/staff/view_records/src/view_records_glue.h"

static const rows_fill_fn view_records_fills[VIEW_RECORDS_TOOLS][STAFF_OUTCOME_BAD_ARGUMENTS + 1] = {
    [STAFF_TOOL_LIST_CONTRACTS] = {[STAFF_OUTCOME_READ] = view_records_fill_list},
    [STAFF_TOOL_SET_CONTRACT] = {[STAFF_OUTCOME_CHANGED] = view_records_fill_set_contract,
                                 [STAFF_OUTCOME_UNCHANGED] = view_records_fill_set_contract,
                                 [STAFF_OUTCOME_REFUSED] = view_records_fill_refused},
    [STAFF_TOOL_SET_ROLE] = {[STAFF_OUTCOME_CHANGED] = view_records_fill_set_role,
                             [STAFF_OUTCOME_UNCHANGED] = view_records_fill_set_role,
                             [STAFF_OUTCOME_REFUSED] = view_records_fill_refused},
    [STAFF_TOOL_APPROVE_SCHEDULE] = {[STAFF_OUTCOME_CHANGED] = view_records_fill_approve,
                                     [STAFF_OUTCOME_REFUSED] = view_records_fill_refused},
    [STAFF_TOOL_EXPORT_SCHEDULE] = {[STAFF_OUTCOME_READ] = view_records_fill_export},
};

static view_records_plan view_records_broken(void) {
    return (view_records_plan){.fill = view_records_fill_broken, .is_error = 1};
}

static bool view_records_role_holds(const staff_answered_records *event) {
    if (event->outcome == STAFF_OUTCOME_REFUSED) return true;
    return event->role <= STAFF_ROLE_LAST && event->position >= 1u && event->position <= SHIFTS_POSITIONS_CAP;
}

static bool view_records_arguments_hold(const view_records_subject *subject) {
    const staff_answered_records *event = subject->answered;
    switch (event->call.ticket.tool) {
        case STAFF_TOOL_SET_CONTRACT:
            return event->outcome == STAFF_OUTCOME_REFUSED || contracts_get(subject->book, event->contract) != NULL;
        case STAFF_TOOL_SET_ROLE: return view_records_role_holds(event);
        case STAFF_TOOL_APPROVE_SCHEDULE: return contracts_month_ok(event->month_day);
        case STAFF_TOOL_EXPORT_SCHEDULE:
            return contracts_month_ok(event->month_day) && event->part >= STAFF_PART_SCHEDULE &&
                   event->part <= STAFF_PART_HOURS;
        default: return true;
    }
}

static bool view_records_ours(uint16_t tool) {
    return tool == STAFF_TOOL_LIST_CONTRACTS || tool == STAFF_TOOL_SET_CONTRACT || tool == STAFF_TOOL_SET_ROLE ||
           tool == STAFF_TOOL_APPROVE_SCHEDULE || tool == STAFF_TOOL_EXPORT_SCHEDULE;
}

static bool view_records_state_holds(const view_records_subject *subject) {
    return subject->book != NULL && subject->roster != NULL && subject->calendar != NULL && subject->people != NULL &&
           subject->scratch != NULL;
}

view_records_plan view_records_plan_for(const view_records_subject *subject, uint32_t tail_bytes) {
    const staff_answered_records *event = subject->answered;
    rows_fill_fn fill;
    if (event->text_bytes != tail_bytes || !view_records_ours(event->call.ticket.tool)) return view_records_broken();
    if (!view_records_state_holds(subject) || event->outcome > STAFF_OUTCOME_BAD_ARGUMENTS) return view_records_broken();
    if (event->outcome == STAFF_OUTCOME_BAD_ARGUMENTS && tail_bytes > 0u) {
        return (view_records_plan){.fill = view_records_fill_bad_arguments, .is_error = 1};
    }
    fill = view_records_fills[event->call.ticket.tool][event->outcome];
    if (fill == NULL || !view_records_arguments_hold(subject)) return view_records_broken();
    return (view_records_plan){.fill = fill, .is_error = event->outcome == STAFF_OUTCOME_REFUSED ? 1u : 0u};
}

int64_t view_records_seconds_of(int64_t time_us) {
    const int64_t microseconds = 1000000;
    if (time_us == INT64_MIN) return 0;
    return time_us / microseconds;
}

static void view_records_open(view_records_subject *subject, const ev_view *view, const ev_head *head) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    subject->book = view_records_read_book(view);
    subject->roster = view_records_read_roster(view);
    subject->calendar = view_records_read_calendar(view);
    subject->people = view_records_read_people(view);
    subject->text = (core_str_t){.ptr = (const char *)tail, .len = tail_bytes};
    subject->now_utc = view_records_seconds_of(head->time_us);
    subject->reader = (shifts_reader){.roster = subject->roster, .calendar = subject->calendar};
    subject->world = (contracts_world){.book = subject->book, .reader = &subject->reader};
}

static void view_records_attach(view_records_subject *subject, ev_out *out) {
    uint32_t scratch_bytes = 0;
    void *scratch = ev_scratch(out, &scratch_bytes);
    if (scratch != NULL && scratch_bytes == sizeof(view_records_scratch)) subject->scratch = scratch;
}

void view_records_on_answered(const ev_view *view, const ev_head *head, const staff_answered_records *event,
                              ev_out *out) {
    view_records_subject subject = {.answered = event};
    view_records_plan plan;
    view_records_open(&subject, view, head);
    view_records_attach(&subject, out);
    plan = view_records_plan_for(&subject, (uint32_t)subject.text.len);
    rows_reply reply = {.fill = plan.fill, .subject = &subject, .is_error = plan.is_error};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, event->call.ticket.conn, &fixed);
    unsigned char *reply_tail = view_records_emit_call_reply(out, &fixed, bytes);
    if (reply_tail == NULL) return;
    if (bytes > 0u) rows_fill(&reply, reply_tail, bytes);
    ev_commit(out);
}
