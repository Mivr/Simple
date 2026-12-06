#ifndef SYSTEMS_FRONT_SHARED_FRONT_PEOPLE_FRONT_PEOPLE_H
#define SYSTEMS_FRONT_SHARED_FRONT_PEOPLE_FRONT_PEOPLE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/venue/people/catalog/people_catalog.h"

enum { FRONT_PEOPLE_PERSON_BYTES = 136, FRONT_PEOPLE_STATE_BYTES = 17416 };

typedef struct front_people_person {
    uint32_t number;
    uint8_t active;
    uint8_t reserved[3];
    char name[PEOPLE_NAME_MAX];
    char email[PEOPLE_EMAIL_MAX];
} front_people_person;

typedef struct front_people_people {
    front_people_person person[PEOPLE_CAP];
    uint32_t n_people;
    uint32_t n_rejected;
} front_people_people;

typedef struct front_people_state {
    front_people_people people;
} front_people_state;

_Static_assert(sizeof(front_people_person) == FRONT_PEOPLE_PERSON_BYTES, "a person record is 136 bytes");
_Static_assert(offsetof(front_people_person, name) == 8, "front_people_person has no implicit padding");
_Static_assert(offsetof(front_people_person, email) == 72, "front_people_person has no implicit padding");
_Static_assert(sizeof(front_people_people) == FRONT_PEOPLE_STATE_BYTES, "the people state is 17416 bytes");
_Static_assert(sizeof(front_people_state) == FRONT_PEOPLE_STATE_BYTES, "the module state is the people state");

extern const ev_module front_people_module;

bool front_people_exists(const front_people_people *state, uint32_t person);
bool front_people_active(const front_people_people *state, uint32_t person);
core_str_t front_people_name(const front_people_people *state, uint32_t person);
core_str_t front_people_email(const front_people_people *state, uint32_t person);
uint32_t front_people_count(const front_people_people *state);

#endif
