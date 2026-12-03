#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/people/people_view/src/people_view_glue.h"

static const char *const people_view_heads[PEOPLE_TOOL_COUNT][2] = {
    [PEOPLE_TOOL_ADD] = {"Added.\n", NULL},
    [PEOPLE_TOOL_UPDATE] = {"Updated.\n", "No change.\n"},
    [PEOPLE_TOOL_REMOVE] = {"Removed.\n", "Already removed.\n"},
};

static const rows_fill_fn people_view_refusals[] = {
    [0] = people_view_fill_internal,
    [PEOPLE_REJECT_FULL] = people_view_fill_full,
    [PEOPLE_REJECT_BAD_COMMAND] = people_view_fill_not_understood,
    [PEOPLE_REJECT_BAD_NAME] = people_view_fill_bad_name,
    [PEOPLE_REJECT_BAD_EMAIL] = people_view_fill_bad_email,
    [PEOPLE_REJECT_EMAIL_TAKEN] = people_view_fill_email_taken,
    [PEOPLE_REJECT_NO_PERSON] = people_view_fill_no_person,
    [PEOPLE_REJECT_REMOVED] = people_view_fill_removed,
};

static people_view_plan people_view_broken(void) {
    return (people_view_plan){.fill = people_view_fill_broken, .is_error = 1};
}

static people_view_plan people_view_refusal(const people_answered *event, uint32_t tail_bytes) {
    people_view_plan plan = {.fill = people_view_fill_not_understood, .is_error = 1};
    if (event->reason == 0 && tail_bytes == 0) return people_view_broken();
    if (event->reason < sizeof people_view_refusals / sizeof people_view_refusals[0]) {
        plan.fill = people_view_refusals[event->reason];
    }
    return plan;
}

static people_view_plan people_view_change(const people_answered *event) {
    const char *head = NULL;
    if (event->outcome == PEOPLE_OUTCOME_CHANGED || event->outcome == PEOPLE_OUTCOME_UNCHANGED) {
        head = people_view_heads[event->call.ticket.tool][event->outcome - PEOPLE_OUTCOME_CHANGED];
    }
    if (head == NULL) return people_view_broken();
    if (event->call.ticket.tool == PEOPLE_TOOL_ADD && event->person == 0) return people_view_broken();
    return (people_view_plan){.fill = people_view_fill_headed, .head = head};
}

static people_view_plan people_view_write(const people_answered *event, uint32_t tail_bytes) {
    if (event->outcome == PEOPLE_OUTCOME_REFUSED) return people_view_refusal(event, tail_bytes);
    return people_view_change(event);
}

people_view_plan people_view_plan_for(const people_answered *event, uint32_t tail_bytes) {
    if (event->text_bytes != tail_bytes || event->call.ticket.tool >= PEOPLE_TOOL_COUNT) return people_view_broken();
    if (event->outcome == PEOPLE_OUTCOME_BAD_ARGUMENTS) return (people_view_plan){.fill = people_view_fill_bad_arguments, .is_error = 1};
    if (event->call.ticket.tool != PEOPLE_TOOL_LIST) return people_view_write(event, tail_bytes);
    if (event->outcome != PEOPLE_OUTCOME_READ) return people_view_broken();
    return (people_view_plan){.fill = people_view_fill_list};
}

static const venue_people_people *people_view_read_people(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(venue_people_people));
}

void people_view_on_people_answered(const ev_view *view, const ev_head *head, const people_answered *event, ev_out *out) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    people_view_plan plan = people_view_plan_for(event, tail_bytes);
    people_view_subject subject = {.answered = event, .people = people_view_read_people(view),
                                   .text = {.ptr = (const char *)tail, .len = tail_bytes}, .head = plan.head};
    rows_reply reply = {.fill = plan.fill, .subject = &subject, .is_error = plan.is_error};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, event->call.ticket.conn, &fixed);
    unsigned char *reply_tail = people_view_emit_call_reply(out, &fixed, bytes);
    (void)head;
    if (reply_tail == NULL) return;
    if (bytes > 0u) rows_fill(&reply, reply_tail, bytes);
    ev_commit(out);
}
