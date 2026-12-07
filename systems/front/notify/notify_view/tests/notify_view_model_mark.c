#include <string.h>

#include "systems/front/notify/notify_view/tests/notify_view_model.h"

static void put_broken(const model_case *current, model_text *out) {
    bool listing = current->answered->call.ticket.tool == MODEL_TOOL_LIST;
    bool available = current->list != NULL && current->people != NULL;
    out->is_error = true;
    if (listing || !available) notify_view_model_put_text(out, "notifications are not available.\n");
    else notify_view_model_put_text(out, "Not marked: the change could not be recorded.\n");
}

static void put_tail(const model_case *current, model_text *out) {
    out->is_error = true;
    notify_view_model_put(out, (const char *)current->tail, current->tail_bytes);
    if (current->tail_bytes == 0 || current->tail[current->tail_bytes - 1u] != '\n') notify_view_model_put_text(out, "\n");
}

static void put_refused(const model_case *current, model_text *out) {
    const notify_answered *answered = current->answered;
    const alerts_list *list = current->list;
    out->is_error = true;
    if (answered->reason == NOTIFY_REJECT_NOTES_FULL) {
        uint64_t room = list->note_used >= ALERTS_NOTE_POOL ? 0u : ALERTS_NOTE_POOL - list->note_used;
        notify_view_model_put_text(out, "Refused: there is no room left for notes (");
        notify_view_model_put_number(out, room);
        notify_view_model_put_text(out, " bytes free); mark it done without a note or with a shorter one. Nothing changed.\n");
        return;
    }
    notify_view_model_put_text(out, "Refused: the change is not valid (reason ");
    notify_view_model_put_number(out, answered->reason);
    notify_view_model_put_text(out, "); nothing changed.\n");
}

static void put_done(const model_case *current, model_text *out) {
    const notify_answered *answered = current->answered;
    const alerts_record *record = notify_view_model_record(current, answered->notification);
    bool saved = answered->note_given == 0u || (record->note_bytes > 0u && record->note_at <= ALERTS_NOTE_POOL &&
                                                record->note_bytes <= ALERTS_NOTE_POOL - record->note_at);
    notify_view_model_put_text(out, "Done: notification ");
    notify_view_model_put_number(out, answered->notification);
    notify_view_model_put_text(out, saved ? ".\n" : "; the note was not saved completely.\n");
    notify_view_model_put_line(current, out, answered->notification);
    model_put_open_left(current, out);
}

static void put_unchanged(const model_case *current, model_text *out) {
    const notify_answered *answered = current->answered;
    const alerts_record *record = notify_view_model_record(current, answered->notification);
    notify_view_model_put_text(out, "Unchanged: notification ");
    notify_view_model_put_number(out, answered->notification);
    notify_view_model_put_text(out, " was already done by ");
    notify_view_model_put_person(current, out, record->done_by);
    notify_view_model_put_text(out, " ");
    notify_view_model_put_time(out, record->done_utc);
    notify_view_model_put_text(out, ".\n");
    notify_view_model_put_line(current, out, answered->notification);
    if (answered->note_given != 0u) notify_view_model_put_text(out, "The note was not saved: a done notification keeps what it has.\n");
    model_put_open_left(current, out);
}

static void put_mark(const model_case *current, model_text *out) {
    const notify_answered *answered = current->answered;
    if (answered->outcome == NOTIFY_OUTCOME_REFUSED) {
        if (answered->reason != 0) put_refused(current, out);
        else if (current->tail_bytes > 0) put_tail(current, out);
        else put_broken(current, out);
        return;
    }
    if (notify_view_model_record(current, answered->notification) == NULL) put_broken(current, out);
    else if (answered->outcome == NOTIFY_OUTCOME_CHANGED) put_done(current, out);
    else if (answered->outcome == NOTIFY_OUTCOME_UNCHANGED) put_unchanged(current, out);
    else put_broken(current, out);
}

static bool list_shape_holds(const notify_answered *answered) {
    if (answered->outcome != NOTIFY_OUTCOME_READ) return false;
    if (answered->show < NOTIFY_SHOW_OPEN || answered->show > NOTIFY_SHOW_ALL) return false;
    return answered->from_day <= answered->to_day;
}

void notify_view_model_reply(const model_case *current, model_text *out) {
    const notify_answered *answered = current->answered;
    out->length = 0;
    out->is_error = false;
    out->overflow = false;
    if (answered->text_bytes != current->tail_bytes || answered->call.ticket.tool >= MODEL_TOOLS) {
        put_broken(current, out);
    } else if (answered->outcome == NOTIFY_OUTCOME_BAD_ARGUMENTS) {
        put_tail(current, out);
    } else if (current->list == NULL || current->people == NULL) {
        put_broken(current, out);
    } else if (answered->call.ticket.tool == MODEL_TOOL_LIST) {
        if (list_shape_holds(answered)) notify_view_model_list(current, out);
        else put_broken(current, out);
    } else {
        put_mark(current, out);
    }
}
