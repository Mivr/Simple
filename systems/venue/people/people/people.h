#ifndef SYSTEMS_VENUE_PEOPLE_PEOPLE_PEOPLE_H
#define SYSTEMS_VENUE_PEOPLE_PEOPLE_PEOPLE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"

enum { PEOPLE_BATCH = 64, PEOPLE_ADD_TEXT_MAX = 68, PEOPLE_SEED_BYTES = 12 };

typedef struct people_seed {
    uint32_t next;
    uint8_t done;
    uint8_t reserved[3];
    uint32_t wake_s;
} people_seed;

typedef struct people_state {
    people_seed seed;
} people_state;

_Static_assert(sizeof(people_seed) == PEOPLE_SEED_BYTES, "the seed state is 12 bytes");
_Static_assert(offsetof(people_seed, done) == 4, "people_seed.done is at 4");
_Static_assert(offsetof(people_seed, wake_s) == 8, "people_seed.wake_s is at 8");

extern const ev_module people_module;

bool people_name_ok(core_str_t name);
bool people_email_ok(core_str_t email);

#endif
