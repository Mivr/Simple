#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/shared/money_venue/src/money_venue_part.h"

static uint32_t last_id(const money_venue_people *people) {
    return people->n_people < PEOPLE_CAP ? people->n_people : PEOPLE_CAP;
}

static core_str_t field_of(const char *field, size_t capacity) {
    const char *end = memchr(field, 0, capacity);
    return (core_str_t){field, end == NULL ? capacity : (size_t)(end - field)};
}

static char ascii_lower(char letter) {
    return letter >= 'A' && letter <= 'Z' ? (char)(letter - 'A' + 'a') : letter;
}

static bool email_equal(core_str_t left, core_str_t right) {
    if (left.len != right.len) return false;
    for (size_t index = 0; index < left.len; index++) {
        if (ascii_lower(left.ptr[index]) != ascii_lower(right.ptr[index])) return false;
    }
    return true;
}

static const money_venue_person *record_of(const money_venue_venue *state, uint32_t person) {
    if (!money_venue_person_exists(state, person)) return NULL;
    return &state->people.person[person - 1u];
}

uint32_t money_venue_person_by_email(const money_venue_venue *state, core_str_t email) {
    if (state == NULL || email.ptr == NULL || email.len == 0 || email.len > PEOPLE_EMAIL_MAX) return 0;
    for (uint32_t person = 1; person <= last_id(&state->people); person++) {
        const money_venue_person *record = &state->people.person[person - 1u];
        if (record->active == 0) continue;
        if (email_equal(field_of(record->email, sizeof record->email), email)) return person;
    }
    return 0;
}

bool money_venue_person_exists(const money_venue_venue *state, uint32_t person) {
    return state != NULL && person >= 1 && person <= last_id(&state->people);
}

bool money_venue_person_active(const money_venue_venue *state, uint32_t person) {
    const money_venue_person *record = record_of(state, person);
    return record != NULL && record->active != 0;
}

core_str_t money_venue_person_name(const money_venue_venue *state, uint32_t person) {
    const money_venue_person *record = record_of(state, person);
    if (record == NULL) return (core_str_t){NULL, 0};
    return field_of(record->name, sizeof record->name);
}

core_str_t money_venue_person_email(const money_venue_venue *state, uint32_t person) {
    const money_venue_person *record = record_of(state, person);
    if (record == NULL) return (core_str_t){NULL, 0};
    return field_of(record->email, sizeof record->email);
}

uint32_t money_venue_person_count(const money_venue_venue *state) {
    return state == NULL ? 0 : state->people.n_people;
}
