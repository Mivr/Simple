#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/people/people/src/people_glue.h"

bool people_announceable(const venue_people_people *people, uint32_t person, core_str_t email) {
    if (person == 0u || !people_email_ok(email)) return false;
    return venue_people_by_email(people, email) == person;
}

void people_on_added(const ev_view *view, const ev_head *head, const people_added *event, ev_out *out) {
    const venue_people_people *people = people_read_people(view);
    people_texts texts;
    (void)head;
    if (people == NULL || !people_split(view, event->name_bytes, event->email_bytes, &texts)) return;
    if (people_announceable(people, event->person, texts.second)) (void)people_known(out, 0, event->person, texts.second);
}

void people_on_email_set(const ev_view *view, const ev_head *head, const people_email_set *event, ev_out *out) {
    const venue_people_people *people = people_read_people(view);
    people_texts texts;
    (void)head;
    if (people == NULL || event->person == 0u || !people_split(view, 0, event->email_bytes, &texts)) return;
    if (people_announceable(people, event->person, texts.second)) {
        (void)people_known(out, 0, event->person, texts.second);
        return;
    }
    (void)people_gone(out, event->person);
}

void people_on_removed(const ev_view *view, const ev_head *head, const people_removed *event, ev_out *out) {
    (void)view;
    (void)head;
    if (event->person != 0u) (void)people_gone(out, event->person);
}
