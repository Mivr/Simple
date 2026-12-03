#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/feedback/requests/src/requests_glue.h"

static bool edit_is_malformed(const requests_ask *ask, const feedback_edit *event) {
    bool title = (event->edits & FEEDBACK_EDITS_TITLE) != 0;
    bool body = (event->edits & FEEDBACK_EDITS_BODY) != 0;
    if (ask->seconds <= 0 || !requests_zero(event->reserved, sizeof event->reserved) || ask->split == 0) return true;
    if (event->edits == 0 || (event->edits & ~FEEDBACK_EDITS_ALL) != 0) return true;
    return (event->title_bytes != 0 && !title) || (event->body_bytes != 0 && !body);
}

static requests_problem edit_state(const requests_ask *ask, const requests_entry *entry) {
    if (entry == NULL) return requests_problem_of(FEEDBACK_REJECT_UNKNOWN, 0);
    if (ask->call->ticket.person != entry->author) return requests_problem_of(FEEDBACK_REJECT_NOT_AUTHOR, 0);
    if (!requests_is_open(entry->status)) return requests_problem_of(FEEDBACK_REJECT_CLOSED, 0);
    return requests_problem_of(REQUESTS_NO_PROBLEM, 0);
}

static bool edit_bad_length(const feedback_edit *event) {
    bool title = (event->edits & FEEDBACK_EDITS_TITLE) != 0;
    if (title && (event->title_bytes == 0 || event->title_bytes > FEEDBACK_TITLE_MAX)) return true;
    return event->body_bytes > FEEDBACK_BODY_MAX;
}

static requests_problem edit_texts(const requests_ask *ask, const feedback_edit *event) {
    requests_problem problem = requests_problem_of(REQUESTS_NO_PROBLEM, 0);
    if ((event->edits & FEEDBACK_EDITS_TITLE) != 0) problem = requests_text_problem(ask->first, FEEDBACK_FIELD_TITLE);
    if (problem.reason != REQUESTS_NO_PROBLEM || (event->edits & FEEDBACK_EDITS_BODY) == 0) return problem;
    return requests_text_problem(ask->second, FEEDBACK_FIELD_BODY);
}

static requests_problem edit_content(const requests_ask *ask, const requests_entry *entry, const feedback_edit *event) {
    requests_problem problem;
    if (edit_bad_length(event)) return requests_problem_of(FEEDBACK_REJECT_BAD_LENGTH, 0);
    if (ask->book->n_changes >= FEEDBACK_CHANGES_CAP) return requests_problem_of(FEEDBACK_REJECT_CHANGES_FULL, 0);
    problem = edit_texts(ask, event);
    if (problem.reason != REQUESTS_NO_PROBLEM) return problem;
    if ((event->edits & FEEDBACK_EDITS_BODY) != 0 && !requests_body_fits(ask->book, entry->body_len, event->body_bytes)) {
        return requests_problem_of(FEEDBACK_REJECT_CHANGES_FULL, 0);
    }
    return problem;
}

static requests_problem edit_problem(const requests_ask *ask, const requests_entry *entry, const feedback_edit *event) {
    requests_problem problem;
    if (edit_is_malformed(ask, event)) return requests_problem_of(FEEDBACK_REJECT_MALFORMED, 0);
    if (ask->call->ticket.person == 0) return requests_problem_of(FEEDBACK_REJECT_NOBODY, 0);
    problem = edit_state(ask, entry);
    if (problem.reason != REQUESTS_NO_PROBLEM) return problem;
    return edit_content(ask, entry, event);
}

static bool edit_emit(ev_out *out, const requests_ask *ask, const feedback_edit *event) {
    feedback_edited edited = {.request = event->request, .editor = ask->call->ticket.person,
                              .title_bytes = event->title_bytes, .body_bytes = event->body_bytes, .edits = event->edits};
    unsigned char *tail = requests_emit_edited(out, &edited, (uint32_t)event->title_bytes + event->body_bytes);
    if (tail == NULL) return false;
    requests_put_tail(tail, ask);
    ev_commit(out);
    return requests_changed(out, ask, event->request);
}

void requests_on_edit(const ev_view *view, const ev_head *head, const feedback_edit *event, ev_out *out) {
    requests_ask ask = {.command = FEEDBACK_COMMAND_EDIT};
    requests_problem problem;
    requests_start(&ask, view, head, &event->call);
    if (ask.book == NULL || !requests_call_holds(&event->call)) return;
    (void)requests_split(view, event->title_bytes, event->body_bytes, &ask);
    problem = edit_problem(&ask, requests_get(ask.book, event->request), event);
    if (problem.reason != REQUESTS_NO_PROBLEM) {
        (void)requests_refuse(out, &ask, event->request, &problem);
        return;
    }
    (void)edit_emit(out, &ask, event);
}
