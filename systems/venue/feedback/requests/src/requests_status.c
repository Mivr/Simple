#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/feedback/requests/src/requests_glue.h"

static bool status_is_malformed(const requests_ask *ask, const feedback_set_status *event) {
    if (ask->seconds <= 0 || !requests_zero(event->reserved, sizeof event->reserved) || ask->split == 0) return true;
    if (event->note_bytes > FEEDBACK_NOTE_MAX) return true;
    return event->duplicate_of != 0 && event->status != FEEDBACK_STATUS_DUPLICATE;
}

static bool is_same_status(const requests_entry *entry, const feedback_set_status *event) {
    if (event->status != entry->status) return false;
    return event->status != FEEDBACK_STATUS_DUPLICATE || event->duplicate_of == entry->duplicate_of;
}

static uint8_t withdrawal_problem(const requests_ask *ask, const requests_entry *entry, const feedback_set_status *event) {
    bool by_author = ask->call->ticket.person == entry->author;
    if (entry->status == FEEDBACK_STATUS_WITHDRAWN && !by_author) return FEEDBACK_REJECT_WITHDRAWN;
    if (event->status != FEEDBACK_STATUS_WITHDRAWN) return REQUESTS_NO_PROBLEM;
    if (!by_author) return FEEDBACK_REJECT_NOT_AUTHOR;
    if (!requests_is_open(entry->status)) return FEEDBACK_REJECT_CLOSED;
    return REQUESTS_NO_PROBLEM;
}

static bool is_bad_duplicate(const requests_ask *ask, const feedback_set_status *event) {
    const requests_entry *original;
    if (event->status != FEEDBACK_STATUS_DUPLICATE) return false;
    original = requests_get(ask->book, event->duplicate_of);
    return original == NULL || event->duplicate_of == event->request || original->status == FEEDBACK_STATUS_DUPLICATE;
}

static requests_problem status_state(const requests_ask *ask, const requests_entry *entry, const feedback_set_status *event) {
    requests_problem problem = requests_text_problem(ask->first, FEEDBACK_FIELD_NONE);
    uint8_t reason;
    if (event->status == 0 || event->status > REQUESTS_STATUS_LAST) return requests_problem_of(FEEDBACK_REJECT_BAD_STATUS, 0);
    if (problem.reason != REQUESTS_NO_PROBLEM) return problem;
    if (is_same_status(entry, event)) return requests_problem_of(FEEDBACK_REJECT_SAME_STATUS, 0);
    reason = withdrawal_problem(ask, entry, event);
    if (reason != REQUESTS_NO_PROBLEM) return requests_problem_of(reason, 0);
    if (is_bad_duplicate(ask, event)) return requests_problem_of(FEEDBACK_REJECT_BAD_DUPLICATE, 0);
    if (ask->book->n_changes >= FEEDBACK_CHANGES_CAP) return requests_problem_of(FEEDBACK_REJECT_CHANGES_FULL, 0);
    return problem;
}

static requests_problem status_problem(const requests_ask *ask, const requests_entry *entry,
                                       const feedback_set_status *event) {
    if (status_is_malformed(ask, event)) return requests_problem_of(FEEDBACK_REJECT_MALFORMED, 0);
    if (ask->call->ticket.person == 0) return requests_problem_of(FEEDBACK_REJECT_NOBODY, 0);
    if (entry == NULL) return requests_problem_of(FEEDBACK_REJECT_UNKNOWN, 0);
    return status_state(ask, entry, event);
}

static bool status_emit(ev_out *out, const requests_ask *ask, const requests_entry *entry, const feedback_set_status *event) {
    feedback_status_set changed = {.request = event->request, .changer = ask->call->ticket.person,
                                   .duplicate_of = event->duplicate_of, .note_bytes = event->note_bytes,
                                   .status = event->status, .from_status = requests_status_of(entry)};
    unsigned char *tail = requests_emit_status_set(out, &changed, event->note_bytes);
    if (tail == NULL) return false;
    requests_put_tail(tail, ask);
    ev_commit(out);
    return requests_changed(out, ask, event->request);
}

void requests_on_set_status(const ev_view *view, const ev_head *head, const feedback_set_status *event, ev_out *out) {
    requests_ask ask = {.command = FEEDBACK_COMMAND_SET_STATUS};
    const requests_entry *entry;
    requests_problem problem;
    requests_start(&ask, view, head, &event->call);
    if (ask.book == NULL || !requests_call_holds(&event->call)) return;
    (void)requests_split(view, event->note_bytes, 0, &ask);
    ask.duplicate_of = event->duplicate_of;
    entry = requests_get(ask.book, event->request);
    problem = status_problem(&ask, entry, event);
    if (problem.reason != REQUESTS_NO_PROBLEM) {
        (void)requests_refuse(out, &ask, event->request, &problem);
        return;
    }
    (void)status_emit(out, &ask, entry, event);
}
