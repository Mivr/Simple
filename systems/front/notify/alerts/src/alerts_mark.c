#include <stdbool.h>
#include <stdint.h>

#include "systems/front/notify/alerts/src/alerts_glue.h"

static uint8_t alerts_mark_field_problem(const alerts_mark *mark) {
    const notify_mark_done *event = mark->event;
    if (event->notification < 1u || event->notification > NOTIFY_CAP || event->call.ticket.person == 0u) {
        return NOTIFY_REJECT_BAD_FIELD;
    }
    if (event->note_bytes > NOTIFY_NOTE_MAX || mark->note.len != event->note_bytes) return NOTIFY_REJECT_BAD_FIELD;
    return 0;
}

uint8_t alerts_mark_problem(const alerts_list *list, const alerts_mark *mark) {
    const alerts_record *record;
    uint8_t problem = alerts_mark_field_problem(mark);
    if (problem != 0u) return problem;
    record = alerts_get(list, mark->event->notification);
    if (record == NULL || (record->state != ALERTS_STATE_OPEN && record->state != ALERTS_STATE_DONE)) {
        return NOTIFY_REJECT_UNKNOWN;
    }
    if (record->state == ALERTS_STATE_DONE) return ALERTS_ALREADY_DONE;
    return mark->event->note_bytes > alerts_note_room(list) ? NOTIFY_REJECT_NOTES_FULL : 0u;
}

static void alerts_mark_act(ev_out *out, const alerts_list *list, const alerts_mark *mark) {
    uint8_t problem = alerts_mark_problem(list, mark);
    if (problem == ALERTS_ALREADY_DONE) {
        (void)alerts_answer(out, mark, NOTIFY_OUTCOME_UNCHANGED, 0);
    } else if (problem != 0u) {
        if (alerts_say_refused(out, mark, problem)) (void)alerts_answer(out, mark, NOTIFY_OUTCOME_REFUSED, problem);
    } else if (alerts_say_done(out, mark)) {
        (void)alerts_answer(out, mark, NOTIFY_OUTCOME_CHANGED, 0);
    }
}

void alerts_on_mark_done(const ev_view *view, const ev_head *head, const notify_mark_done *event, ev_out *out) {
    const alerts_list *list = alerts_read_list(view);
    alerts_mark mark = {.event = event, .note = alerts_view_text(view, event->note_bytes)};
    (void)head;
    if (list == NULL || !alerts_call_holds(&event->call)) return;
    alerts_mark_act(out, list, &mark);
}
