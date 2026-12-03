#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/shared/venue_people/venue_people.h"

static uint32_t last_id(const venue_people_people *state) {
    return state->n_people < PEOPLE_CAP ? state->n_people : PEOPLE_CAP;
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

static const venue_people_person *record_of(const venue_people_people *state, uint32_t person) {
    if (!venue_people_exists(state, person)) return NULL;
    return &state->person[person - 1u];
}

uint32_t venue_people_holder(const venue_people_people *state, core_str_t email, uint32_t except) {
    if (state == NULL || email.ptr == NULL || email.len == 0 || email.len > PEOPLE_EMAIL_MAX) return 0;
    for (uint32_t person = 1; person <= last_id(state); person++) {
        const venue_people_person *record = &state->person[person - 1u];
        if (person == except || record->active == 0) continue;
        if (email_equal(field_of(record->email, sizeof record->email), email)) return person;
    }
    return 0;
}

uint32_t venue_people_by_email(const venue_people_people *state, core_str_t email) {
    return venue_people_holder(state, email, 0);
}

bool venue_people_exists(const venue_people_people *state, uint32_t person) {
    return state != NULL && person >= 1 && person <= last_id(state);
}

bool venue_people_active(const venue_people_people *state, uint32_t person) {
    const venue_people_person *record = record_of(state, person);
    return record != NULL && record->active != 0;
}

core_str_t venue_people_name(const venue_people_people *state, uint32_t person) {
    const venue_people_person *record = record_of(state, person);
    if (record == NULL) return (core_str_t){NULL, 0};
    return field_of(record->name, sizeof record->name);
}

core_str_t venue_people_email(const venue_people_people *state, uint32_t person) {
    const venue_people_person *record = record_of(state, person);
    if (record == NULL) return (core_str_t){NULL, 0};
    return field_of(record->email, sizeof record->email);
}

uint32_t venue_people_count(const venue_people_people *state) {
    return state == NULL ? 0 : state->n_people;
}
