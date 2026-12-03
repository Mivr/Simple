#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/shared/venue_people/src/venue_people_glue.h"

static void count_unapplied(venue_people_people *state) {
    if (state->n_rejected < UINT32_MAX) state->n_rejected++;
}

static venue_people_person *known(venue_people_people *state, uint32_t person) {
    if (person == 0 || person > state->n_people || person > PEOPLE_CAP) return NULL;
    return &state->person[person - 1u];
}

static bool text_fits(ev_bytes tail, uint32_t name_bytes, uint32_t email_bytes) {
    if (name_bytes > PEOPLE_NAME_MAX || email_bytes > PEOPLE_EMAIL_MAX) return false;
    return tail.len == name_bytes + email_bytes;
}

static void store(char *field, size_t capacity, const unsigned char *bytes, uint32_t length) {
    memset(field, 0, capacity);
    memcpy(field, bytes, length);
}

static bool placeable(const venue_people_people *state, uint32_t person) {
    if (person == 0 || person > PEOPLE_CAP) return false;
    return person - 1u <= state->n_people;
}

void venue_people_people_on_added(venue_people_people *state, const ev_head *head, const people_added *event, ev_bytes tail) {
    venue_people_person *record;
    (void)head;
    if (!placeable(state, event->person) || !text_fits(tail, event->name_bytes, event->email_bytes)) {
        count_unapplied(state);
        return;
    }
    record = &state->person[event->person - 1u];
    record->number = event->person;
    record->active = 1;
    memset(record->reserved, 0, sizeof record->reserved);
    store(record->name, sizeof record->name, tail.bytes, event->name_bytes);
    store(record->email, sizeof record->email, tail.bytes + event->name_bytes, event->email_bytes);
    if (event->person > state->n_people) state->n_people = event->person;
}

void venue_people_people_on_named(venue_people_people *state, const ev_head *head, const people_named *event, ev_bytes tail) {
    venue_people_person *record = known(state, event->person);
    (void)head;
    if (record == NULL || !text_fits(tail, event->name_bytes, 0)) {
        count_unapplied(state);
        return;
    }
    store(record->name, sizeof record->name, tail.bytes, event->name_bytes);
}

void venue_people_people_on_email_set(venue_people_people *state, const ev_head *head, const people_email_set *event,
                                      ev_bytes tail) {
    venue_people_person *record = known(state, event->person);
    (void)head;
    if (record == NULL || !text_fits(tail, 0, event->email_bytes)) {
        count_unapplied(state);
        return;
    }
    store(record->email, sizeof record->email, tail.bytes, event->email_bytes);
}

void venue_people_people_on_removed(venue_people_people *state, const ev_head *head, const people_removed *event) {
    venue_people_person *record = known(state, event->person);
    (void)head;
    if (record == NULL) {
        count_unapplied(state);
        return;
    }
    record->active = 0;
}

void venue_people_people_on_rejected(venue_people_people *state, const ev_head *head, const people_rejected *event) {
    (void)head;
    (void)event;
    count_unapplied(state);
}
