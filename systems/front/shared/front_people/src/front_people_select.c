#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/front/shared/front_people/front_people.h"

static uint32_t last_id(const front_people_people *state) {
    return state->n_people < PEOPLE_CAP ? state->n_people : PEOPLE_CAP;
}

static core_str_t field_of(const char *field, size_t capacity) {
    const char *end = memchr(field, 0, capacity);
    return (core_str_t){field, end == NULL ? capacity : (size_t)(end - field)};
}

static const front_people_person *record_of(const front_people_people *state, uint32_t person) {
    if (!front_people_exists(state, person)) return NULL;
    return &state->person[person - 1u];
}

bool front_people_exists(const front_people_people *state, uint32_t person) {
    return state != NULL && person >= 1 && person <= last_id(state);
}

bool front_people_active(const front_people_people *state, uint32_t person) {
    const front_people_person *record = record_of(state, person);
    return record != NULL && record->active != 0;
}

core_str_t front_people_name(const front_people_people *state, uint32_t person) {
    const front_people_person *record = record_of(state, person);
    if (record == NULL) return (core_str_t){NULL, 0};
    return field_of(record->name, sizeof record->name);
}

core_str_t front_people_email(const front_people_people *state, uint32_t person) {
    const front_people_person *record = record_of(state, person);
    if (record == NULL) return (core_str_t){NULL, 0};
    return field_of(record->email, sizeof record->email);
}

uint32_t front_people_count(const front_people_people *state) {
    return state == NULL ? 0 : state->n_people;
}
