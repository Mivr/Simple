#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/people/people/src/people_glue.h"

typedef enum people_step { STEP_SAME, STEP_CHANGED, STEP_REFUSED, STEP_STOPPED } people_step;

typedef struct people_update_job {
    const venue_people_people *people;
    const people_request *request;
    people_texts texts;
    uint32_t person;
} people_update_job;

static uint8_t people_person_problem(const venue_people_people *people, uint32_t person) {
    if (!venue_people_exists(people, person)) return PEOPLE_REJECT_NO_PERSON;
    if (!venue_people_active(people, person)) return PEOPLE_REJECT_REMOVED;
    return 0;
}

static uint8_t people_email_problem(const people_update_job *job, uint32_t *holder) {
    core_str_t email = job->texts.second;
    *holder = 0;
    if (email.len == 0) return 0;
    if (!people_email_ok(email)) return PEOPLE_REJECT_BAD_EMAIL;
    *holder = venue_people_holder(job->people, email, job->person);
    return *holder != 0 ? PEOPLE_REJECT_EMAIL_TAKEN : 0;
}

static bool people_put_email_set(ev_out *out, uint32_t person, core_str_t email) {
    people_email_set event = {.person = person, .email_bytes = (uint16_t)email.len};
    unsigned char *tail = people_emit_people_email_set(out, &event, (uint32_t)email.len);
    if (tail == NULL) return false;
    if (email.len > 0) memcpy(tail, email.ptr, email.len);
    ev_commit(out);
    return true;
}

static bool people_put_named(ev_out *out, uint32_t person, core_str_t name) {
    people_named event = {.person = person, .name_bytes = (uint16_t)name.len};
    unsigned char *tail = people_emit_people_named(out, &event, (uint32_t)name.len);
    if (tail == NULL) return false;
    if (name.len > 0) memcpy(tail, name.ptr, name.len);
    ev_commit(out);
    return true;
}

static people_step people_email_step(ev_out *out, const people_update_job *job, people_problem *problem) {
    core_str_t email = job->texts.second;
    problem->reason = people_email_problem(job, &problem->holder);
    if (problem->reason != 0) return STEP_REFUSED;
    if (people_same_text(venue_people_email(job->people, job->person), email)) return STEP_SAME;
    return people_put_email_set(out, job->person, email) ? STEP_CHANGED : STEP_STOPPED;
}

static people_step people_name_step(ev_out *out, const people_update_job *job, people_problem *problem) {
    core_str_t name = job->texts.first;
    if (!people_name_ok(name)) {
        problem->reason = PEOPLE_REJECT_BAD_NAME;
        return STEP_REFUSED;
    }
    if (people_same_text(venue_people_name(job->people, job->person), name)) return STEP_SAME;
    return people_put_named(out, job->person, name) ? STEP_CHANGED : STEP_STOPPED;
}

static bool people_update_steps(ev_out *out, const people_update_job *job, people_problem *problem, bool *changed) {
    people_step email = STEP_SAME;
    people_step name = STEP_SAME;
    if (job->request->email_given) email = people_email_step(out, job, problem);
    if (email == STEP_STOPPED) return false;
    if (email != STEP_REFUSED && job->request->name_given) name = people_name_step(out, job, problem);
    *changed = email == STEP_CHANGED || name == STEP_CHANGED;
    return name != STEP_STOPPED;
}

static void people_update_run(ev_out *out, const people_update_job *job) {
    people_problem problem = {.person = job->person};
    bool changed = false;
    problem.reason = people_person_problem(job->people, job->person);
    if (problem.reason == 0 && !people_update_steps(out, job, &problem, &changed)) return;
    if (problem.reason != 0) {
        (void)people_refuse(out, job->request, &problem);
        return;
    }
    (void)people_answer(out, job->request, changed ? PEOPLE_OUTCOME_CHANGED : PEOPLE_OUTCOME_UNCHANGED, &problem);
}

void people_on_update(const ev_view *view, const ev_head *head, const people_update *event, ev_out *out) {
    people_request request = {.call = &event->call, .kind = PEOPLE_REQUEST_UPDATE,
                              .name_given = event->name_given != 0u, .email_given = event->email_given != 0u};
    people_problem broken = {.reason = PEOPLE_REJECT_BAD_COMMAND};
    people_update_job job = {.people = people_read_people(view), .request = &request, .person = event->person};
    (void)head;
    if (job.people == NULL || !people_call_holds(&event->call)) return;
    if (!people_texts_fit(event->name_bytes, event->email_bytes) || (!request.name_given && !request.email_given) ||
        !people_split(view, event->name_bytes, event->email_bytes, &job.texts)) {
        (void)people_refuse(out, &request, &broken);
        return;
    }
    request.text = job.texts.second;
    people_update_run(out, &job);
}
