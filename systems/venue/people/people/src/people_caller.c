#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/people/people/src/people_glue.h"

static bool people_caller_refuse(ev_out *out, uint64_t conn, core_str_t email, uint8_t reason) {
    caller_refused refused = {.conn = conn, .email_bytes = (uint16_t)email.len, .reason = reason};
    unsigned char *tail = people_emit_caller_refused(out, &refused, (uint32_t)email.len);
    if (tail == NULL) return false;
    if (email.len > 0) memcpy(tail, email.ptr, email.len);
    ev_commit(out);
    return true;
}

static bool people_add_fits(core_str_t name, core_str_t email) {
    size_t stored = people_same_text(name, people_local_part(email)) ? 0u : name.len;
    if (name.len > PEOPLE_NAME_MAX || email.len > PEOPLE_EMAIL_MAX) return false;
    return stored + email.len <= PEOPLE_ADD_TEXT_MAX;
}

static uint8_t people_caller_limit(const venue_people_people *people, core_str_t name, core_str_t email) {
    if (!people_email_ok(email)) return CALLER_BAD_EMAIL;
    if (venue_people_count(people) >= PEOPLE_CAP) return CALLER_FULL;
    if (!people_add_fits(name, email)) return CALLER_BAD_EMAIL;
    return 0;
}

static void people_caller_add(ev_out *out, const venue_people_people *people, uint64_t conn, const people_texts *texts) {
    people_request request = {.kind = PEOPLE_REQUEST_CALLER};
    people_problem problem = {0};
    core_str_t email = texts->first;
    problem.reason = people_add_problem(people, texts->second, email, &problem.holder);
    if (problem.reason != 0) {
        if (people_reject(out, &request, &problem)) (void)people_caller_refuse(out, conn, email, CALLER_NOT_ADDED);
        return;
    }
    problem.person = venue_people_count(people) + 1u;
    if (!people_emit_new_person(out, problem.person, texts->second, email)) return;
    (void)people_known(out, conn, problem.person, email);
}

static void people_caller_answer(ev_out *out, const venue_people_people *people, uint64_t conn, const people_texts *texts) {
    uint32_t holder = venue_people_by_email(people, texts->first);
    uint8_t reason;
    if (holder != 0u) {
        (void)people_known(out, conn, holder, venue_people_email(people, holder));
        return;
    }
    reason = people_caller_limit(people, texts->second, texts->first);
    if (reason != 0u) {
        (void)people_caller_refuse(out, conn, texts->first, reason);
        return;
    }
    people_caller_add(out, people, conn, texts);
}

void people_on_caller_ask(const ev_view *view, const ev_head *head, const caller_ask *event, ev_out *out) {
    const venue_people_people *people = people_read_people(view);
    people_texts texts;
    (void)head;
    if (people == NULL || event->email_bytes > CALLER_EMAIL_MAX || event->name_bytes > CALLER_NAME_MAX) return;
    if (!people_split(view, event->email_bytes, event->name_bytes, &texts)) return;
    people_caller_answer(out, people, event->conn, &texts);
}
