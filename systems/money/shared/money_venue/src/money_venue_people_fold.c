#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/shared/money_venue/src/money_venue_part.h"

static void count_unapplied(money_venue_people *state) {
    if (state->n_rejected < UINT32_MAX) state->n_rejected++;
}

static money_venue_person *known(money_venue_people *state, uint32_t person) {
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

static bool placeable(const money_venue_people *state, uint32_t person) {
    if (person == 0 || person > PEOPLE_CAP) return false;
    return person - 1u <= state->n_people;
}

void money_venue_apply_person_added(money_venue_people *state, const people_added *event, ev_bytes tail) {
    money_venue_person *record;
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

void money_venue_apply_person_named(money_venue_people *state, const people_named *event, ev_bytes tail) {
    money_venue_person *record = known(state, event->person);
    if (record == NULL || !text_fits(tail, event->name_bytes, 0)) {
        count_unapplied(state);
        return;
    }
    store(record->name, sizeof record->name, tail.bytes, event->name_bytes);
}

void money_venue_apply_person_email_set(money_venue_people *state, const people_email_set *event, ev_bytes tail) {
    money_venue_person *record = known(state, event->person);
    if (record == NULL || !text_fits(tail, 0, event->email_bytes)) {
        count_unapplied(state);
        return;
    }
    store(record->email, sizeof record->email, tail.bytes, event->email_bytes);
}

void money_venue_apply_person_removed(money_venue_people *state, const people_removed *event) {
    money_venue_person *record = known(state, event->person);
    if (record == NULL) {
        count_unapplied(state);
        return;
    }
    record->active = 0;
}
