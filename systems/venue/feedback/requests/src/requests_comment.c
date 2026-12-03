#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/feedback/requests/src/requests_glue.h"

static requests_problem comment_shape(const requests_ask *ask, const feedback_comment *event) {
    if (ask->seconds <= 0 || event->reserved != 0 || ask->split == 0) return requests_problem_of(FEEDBACK_REJECT_MALFORMED, 0);
    if (ask->call->ticket.person == 0) return requests_problem_of(FEEDBACK_REJECT_NOBODY, 0);
    if (requests_get(ask->book, event->request) == NULL) return requests_problem_of(FEEDBACK_REJECT_UNKNOWN, 0);
    if (event->text_bytes == 0 || event->text_bytes > FEEDBACK_COMMENT_MAX) {
        return requests_problem_of(FEEDBACK_REJECT_BAD_LENGTH, 0);
    }
    return requests_problem_of(REQUESTS_NO_PROBLEM, 0);
}

static requests_problem comment_problem(const requests_ask *ask, const feedback_comment *event) {
    requests_problem problem = comment_shape(ask, event);
    if (problem.reason != REQUESTS_NO_PROBLEM) return problem;
    if (ask->book->n_comments >= FEEDBACK_COMMENTS_CAP) return requests_problem_of(FEEDBACK_REJECT_COMMENTS_FULL, 0);
    problem = requests_text_problem(ask->first, FEEDBACK_FIELD_COMMENT);
    if (problem.reason != REQUESTS_NO_PROBLEM) return problem;
    if (!requests_comment_fits(ask->book, event->text_bytes)) return requests_problem_of(FEEDBACK_REJECT_COMMENTS_FULL, 0);
    return problem;
}

static bool comment_emit(ev_out *out, const requests_ask *ask, const feedback_comment *event) {
    feedback_commented commented = {.comment = ask->book->n_comments + 1u, .request = event->request,
                                    .author = ask->call->ticket.person, .text_bytes = event->text_bytes};
    unsigned char *tail = requests_emit_commented(out, &commented, event->text_bytes);
    if (tail == NULL) return false;
    requests_put_tail(tail, ask);
    ev_commit(out);
    return requests_changed(out, ask, event->request);
}

void requests_on_comment(const ev_view *view, const ev_head *head, const feedback_comment *event, ev_out *out) {
    requests_ask ask = {.command = FEEDBACK_COMMAND_COMMENT};
    requests_problem problem;
    requests_start(&ask, view, head, &event->call);
    if (ask.book == NULL || !requests_call_holds(&event->call)) return;
    (void)requests_split(view, event->text_bytes, 0, &ask);
    problem = comment_problem(&ask, event);
    if (problem.reason != REQUESTS_NO_PROBLEM) {
        (void)requests_refuse(out, &ask, event->request, &problem);
        return;
    }
    (void)comment_emit(out, &ask, event);
}
