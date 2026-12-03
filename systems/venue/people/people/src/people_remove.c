#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/people/people/src/people_glue.h"

static void people_remove_run(ev_out *out, const venue_people_people *people, const people_request *request,
                              uint32_t person) {
    people_problem problem = {.person = person};
    people_removed removed = {.person = person};
    if (!venue_people_exists(people, person)) {
        problem.reason = PEOPLE_REJECT_NO_PERSON;
        (void)people_refuse(out, request, &problem);
        return;
    }
    if (venue_people_active(people, person)) {
        if (!people_emit_people_removed(out, &removed)) return;
        (void)people_answer(out, request, PEOPLE_OUTCOME_CHANGED, &problem);
        return;
    }
    (void)people_answer(out, request, PEOPLE_OUTCOME_UNCHANGED, &problem);
}

void people_on_remove(const ev_view *view, const ev_head *head, const people_remove *event, ev_out *out) {
    const venue_people_people *people = people_read_people(view);
    people_request request = {.call = &event->call, .kind = PEOPLE_REQUEST_REMOVE};
    (void)head;
    if (people == NULL || !people_call_holds(&event->call)) return;
    people_remove_run(out, people, &request, event->person);
}
