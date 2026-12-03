#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/feedback/requests/src/requests_glue.h"

static requests_problem open_shape(const requests_ask *ask, const feedback_open *event) {
    if (ask->seconds <= 0 || !requests_zero(event->reserved, sizeof event->reserved) || ask->split == 0) {
        return requests_problem_of(FEEDBACK_REJECT_MALFORMED, 0);
    }
    if (ask->call->ticket.person == 0) return requests_problem_of(FEEDBACK_REJECT_NOBODY, 0);
    if (event->kind != FEEDBACK_KIND_FEATURE && event->kind != FEEDBACK_KIND_BUG) {
        return requests_problem_of(FEEDBACK_REJECT_BAD_KIND, 0);
    }
    if (event->title_bytes == 0 || event->title_bytes > FEEDBACK_TITLE_MAX || event->body_bytes > FEEDBACK_BODY_MAX) {
        return requests_problem_of(FEEDBACK_REJECT_BAD_LENGTH, 0);
    }
    return requests_problem_of(REQUESTS_NO_PROBLEM, 0);
}

static requests_problem open_store(const requests_ask *ask, const feedback_open *event) {
    requests_problem problem;
    if (ask->book->n_requests >= FEEDBACK_CAP) return requests_problem_of(FEEDBACK_REJECT_FULL, 0);
    problem = requests_text_problem(ask->first, FEEDBACK_FIELD_TITLE);
    if (problem.reason != REQUESTS_NO_PROBLEM) return problem;
    problem = requests_text_problem(ask->second, FEEDBACK_FIELD_BODY);
    if (problem.reason != REQUESTS_NO_PROBLEM) return problem;
    if (!requests_body_fits(ask->book, 0, event->body_bytes)) return requests_problem_of(FEEDBACK_REJECT_FULL, 0);
    return problem;
}

static bool open_emit(ev_out *out, const requests_ask *ask, const feedback_open *event) {
    feedback_opened opened = {.request = ask->book->n_requests + 1u, .author = ask->call->ticket.person,
                              .title_bytes = event->title_bytes, .body_bytes = event->body_bytes, .kind = event->kind};
    unsigned char *tail = requests_emit_opened(out, &opened, (uint32_t)event->title_bytes + event->body_bytes);
    if (tail == NULL) return false;
    requests_put_tail(tail, ask);
    ev_commit(out);
    return requests_changed(out, ask, opened.request);
}

void requests_on_open(const ev_view *view, const ev_head *head, const feedback_open *event, ev_out *out) {
    requests_ask ask = {.command = FEEDBACK_COMMAND_OPEN};
    requests_problem problem;
    requests_start(&ask, view, head, &event->call);
    if (ask.book == NULL || !requests_call_holds(&event->call)) return;
    (void)requests_split(view, event->title_bytes, event->body_bytes, &ask);
    problem = open_shape(&ask, event);
    if (problem.reason == REQUESTS_NO_PROBLEM) problem = open_store(&ask, event);
    if (problem.reason != REQUESTS_NO_PROBLEM) {
        (void)requests_refuse(out, &ask, 0, &problem);
        return;
    }
    (void)open_emit(out, &ask, event);
}
