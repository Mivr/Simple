#ifndef SYSTEMS_VENUE_SHARED_VENUE_PEOPLE_VENUE_PEOPLE_H
#define SYSTEMS_VENUE_SHARED_VENUE_PEOPLE_VENUE_PEOPLE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/venue/people/catalog/people_catalog.h"

enum { VENUE_PEOPLE_PERSON_BYTES = 136, VENUE_PEOPLE_STATE_BYTES = 17416 };

typedef struct venue_people_person {
    uint32_t number;
    uint8_t active;
    uint8_t reserved[3];
    char name[PEOPLE_NAME_MAX];
    char email[PEOPLE_EMAIL_MAX];
} venue_people_person;

typedef struct venue_people_people {
    venue_people_person person[PEOPLE_CAP];
    uint32_t n_people;
    uint32_t n_rejected;
} venue_people_people;

typedef struct venue_people_state {
    venue_people_people people;
} venue_people_state;

_Static_assert(sizeof(venue_people_person) == VENUE_PEOPLE_PERSON_BYTES, "a person record is 136 bytes");
_Static_assert(offsetof(venue_people_person, name) == 8, "venue_people_person has no implicit padding");
_Static_assert(offsetof(venue_people_person, email) == 72, "venue_people_person has no implicit padding");
_Static_assert(sizeof(venue_people_people) == VENUE_PEOPLE_STATE_BYTES, "the people state is 17416 bytes");
_Static_assert(sizeof(venue_people_state) == VENUE_PEOPLE_STATE_BYTES, "the module state is the people state");

extern const ev_module venue_people_module;

uint32_t venue_people_holder(const venue_people_people *state, core_str_t email, uint32_t except);
uint32_t venue_people_by_email(const venue_people_people *state, core_str_t email);
bool venue_people_exists(const venue_people_people *state, uint32_t person);
bool venue_people_active(const venue_people_people *state, uint32_t person);
core_str_t venue_people_name(const venue_people_people *state, uint32_t person);
core_str_t venue_people_email(const venue_people_people *state, uint32_t person);
uint32_t venue_people_count(const venue_people_people *state);

#endif
