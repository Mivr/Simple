#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/reservations/reservations_view/src/reservations_view_glue.h"

static reservations_view_plan reservations_view_broken(void) {
    return (reservations_view_plan){.fill = reservations_view_fill_broken, .is_error = 1};
}

static bool reservations_view_shown(const reservations_view_subject *subject) {
    resv_view_row row;
    return resv_view(subject->book, subject->answered->reservation, &row);
}

static reservations_view_plan reservations_view_read(const reservations_view_subject *subject) {
    const reservations_answered *event = subject->answered;
    if (event->outcome != RESERVATIONS_OUTCOME_READ) return reservations_view_broken();
    if (event->call.ticket.tool == RESERVATIONS_TOOL_GET) {
        if (!reservations_view_shown(subject)) return reservations_view_broken();
        return (reservations_view_plan){.fill = reservations_view_fill_get};
    }
    if (event->target != RESERVATIONS_TARGET_EVENT && event->target != RESERVATIONS_TARGET_NIGHT) {
        return reservations_view_broken();
    }
    if (!reservations_view_offset_fits(subject)) {
        return (reservations_view_plan){.fill = reservations_view_fill_offset, .is_error = 1};
    }
    return (reservations_view_plan){.fill = reservations_view_fill_list};
}

static reservations_view_plan reservations_view_write(const reservations_view_subject *subject) {
    const reservations_answered *event = subject->answered;
    if (event->outcome == RESERVATIONS_OUTCOME_REFUSED && event->reason != 0) {
        return (reservations_view_plan){.fill = reservations_view_fill_refused, .is_error = 1};
    }
    if (event->outcome == RESERVATIONS_OUTCOME_REQUESTED && reservations_view_shown(subject)) {
        return (reservations_view_plan){.fill = reservations_view_fill_requested};
    }
    return reservations_view_broken();
}

static bool reservations_view_complete(const reservations_view_subject *subject) {
    return subject->book != NULL && subject->calendar != NULL && subject->people != NULL && subject->scratch != NULL;
}

reservations_view_plan reservations_view_plan_for(const reservations_view_subject *subject, uint32_t tail_bytes) {
    const reservations_answered *event = subject->answered;
    if (event->text_bytes != tail_bytes || event->call.ticket.tool >= RESERVATIONS_TOOL_COUNT) {
        return reservations_view_broken();
    }
    if (!reservations_view_complete(subject)) return reservations_view_broken();
    if (event->outcome == RESERVATIONS_OUTCOME_BAD_ARGUMENTS) {
        return (reservations_view_plan){.fill = reservations_view_fill_bad_arguments, .is_error = 1};
    }
    if (event->call.ticket.tool <= RESERVATIONS_TOOL_GET) return reservations_view_read(subject);
    return reservations_view_write(subject);
}

static reservations_view_subject reservations_view_subject_of(const ev_view *view, const reservations_answered *event,
                                                              ev_out *out) {
    uint32_t tail_bytes = 0;
    uint32_t scratch_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    void *scratch = ev_scratch(out, &scratch_bytes);
    reservations_view_subject subject = {.answered = event, .book = reservations_view_read_book(view),
                                         .calendar = reservations_view_read_calendar(view),
                                         .people = reservations_view_read_people(view),
                                         .text = {.ptr = (const char *)tail, .len = tail_bytes}};
    if (scratch != NULL && scratch_bytes == sizeof(reservations_view_scratch)) subject.scratch = scratch;
    return subject;
}

void reservations_view_on_answered(const ev_view *view, const ev_head *head, const reservations_answered *event,
                                   ev_out *out) {
    reservations_view_subject subject = reservations_view_subject_of(view, event, out);
    reservations_view_plan plan = reservations_view_plan_for(&subject, (uint32_t)subject.text.len);
    rows_reply reply = {.fill = plan.fill, .subject = &subject, .is_error = plan.is_error};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, event->call.ticket.conn, &fixed);
    unsigned char *reply_tail = reservations_view_emit_call_reply(out, &fixed, bytes);
    (void)head;
    if (reply_tail == NULL) return;
    if (bytes > 0u) rows_fill(&reply, reply_tail, bytes);
    ev_commit(out);
}
