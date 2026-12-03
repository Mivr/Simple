#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/people/people/src/people_glue.h"

uint8_t people_add_problem(const venue_people_people *people, core_str_t name, core_str_t email, uint32_t *holder) {
    *holder = 0;
    if (name.len == 0 && email.len == 0) return PEOPLE_REJECT_BAD_NAME;
    if (name.len > 0 && !people_name_ok(name)) return PEOPLE_REJECT_BAD_NAME;
    if (email.len > 0 && !people_email_ok(email)) return PEOPLE_REJECT_BAD_EMAIL;
    if (email.len > 0) *holder = venue_people_by_email(people, email);
    if (*holder != 0) return PEOPLE_REJECT_EMAIL_TAKEN;
    if (venue_people_count(people) >= PEOPLE_CAP) return PEOPLE_REJECT_FULL;
    return 0;
}

static void people_add_run(ev_out *out, const venue_people_people *people, const people_request *request,
                           const people_texts *texts) {
    people_problem problem = {0};
    problem.reason = people_add_problem(people, texts->first, texts->second, &problem.holder);
    if (problem.reason != 0) {
        (void)people_refuse(out, request, &problem);
        return;
    }
    problem.person = venue_people_count(people) + 1u;
    if (!people_emit_new_person(out, problem.person, texts->first, texts->second)) return;
    (void)people_answer(out, request, PEOPLE_OUTCOME_CHANGED, &problem);
}

void people_on_add(const ev_view *view, const ev_head *head, const people_add *event, ev_out *out) {
    const venue_people_people *people = people_read_people(view);
    people_request request = {.call = &event->call, .kind = PEOPLE_REQUEST_ADD};
    people_problem broken = {.reason = PEOPLE_REJECT_BAD_COMMAND};
    people_texts texts;
    (void)head;
    if (people == NULL || !people_call_holds(&event->call)) return;
    if (!people_texts_fit(event->name_bytes, event->email_bytes) ||
        !people_split(view, event->name_bytes, event->email_bytes, &texts)) {
        (void)people_refuse(out, &request, &broken);
        return;
    }
    request.text = texts.second;
    people_add_run(out, people, &request, &texts);
}
