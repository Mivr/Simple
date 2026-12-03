#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/people/people/src/people_glue.h"

bool people_announceable(const venue_people_people *people, uint32_t person, core_str_t email) {
    if (person == 0u || !people_email_ok(email)) return false;
    return venue_people_by_email(people, email) == person;
}

static bool people_wins(const venue_people_people *people, uint32_t person, core_str_t email) {
    uint32_t other;
    if (person == 0u || !people_email_ok(email)) return false;
    other = venue_people_holder(people, email, person);
    return other == 0u || other > person;
}

static bool people_placeable(const venue_people_people *people, uint32_t person) {
    return person >= 1u && person <= PEOPLE_CAP && person - 1u <= venue_people_count(people);
}

void people_on_added(const ev_view *view, const ev_head *head, const people_added *event, ev_out *out) {
    const venue_people_people *people = people_read_people(view);
    people_texts texts;
    (void)head;
    if (people == NULL || !people_texts_fit(event->name_bytes, event->email_bytes)) return;
    if (!people_split(view, event->name_bytes, event->email_bytes, &texts)) return;
    if (!people_placeable(people, event->person)) return;
    if (people_wins(people, event->person, texts.second)) (void)people_known(out, 0, event->person, texts.second);
}

void people_on_email_set(const ev_view *view, const ev_head *head, const people_email_set *event, ev_out *out) {
    const venue_people_people *people = people_read_people(view);
    people_texts texts;
    (void)head;
    if (people == NULL || !venue_people_exists(people, event->person)) return;
    if (!people_texts_fit(0, event->email_bytes) || !people_split(view, 0, event->email_bytes, &texts)) return;
    if (venue_people_active(people, event->person) && people_wins(people, event->person, texts.second)) {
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
