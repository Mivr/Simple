#ifndef LIB_RT_EVSTEP_TESTS_FLIP_H
#define LIB_RT_EVSTEP_TESTS_FLIP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evstep/tests/kit.h"

enum {
    FLIP_GO = EV_SCOPE_KINDS + 0,
    FLIP_FAR_NOTE = EV_SCOPE_KINDS + 0,
    FLIP_HAND_INSTANCE = 0,
    FLIP_NEAR_INSTANCE = 1,
    FLIP_KEEP_BYTES = 21,
    FLIP_OWNED_AT = 3,
    FLIP_OWNED_BYTES = 7,
    FLIP_FAR_BYTES = 13,
    FLIP_ROOM_BYTES = 40,
    FLIP_STATES = 3,
    FLIP_NEAR_STATE = 0,
    FLIP_LATE_STATE = 1,
    FLIP_FAR_STATE = 2
};

typedef struct flip_edit {
    unsigned char *target;
    unsigned char image[FLIP_ROOM_BYTES];
    uint32_t bytes;
    bool armed;
} flip_edit;

typedef struct flip_state {
    unsigned char *bytes;
    uint32_t count;
} flip_state;

typedef struct flip_change {
    flip_edit *edit;
    uint16_t instance;
    uint16_t state;
    uint32_t offset;
} flip_change;

extern const flip_state flip_states[FLIP_STATES];

lab_kit *flip_open(void);
flip_change flip_by_handler(void);
flip_change flip_by_fold(void);
void flip_arm(lab_kit *kit, const flip_change *change);
bool flip_refused_by(const lab_kit *kit, evstep_rc result, uint16_t instance);
bool flip_refused(lab_kit *kit, const flip_change *change, unsigned char mask);
bool flip_owned_by_the_fold(const flip_change *change);
unsigned char flip_initial_byte(uint16_t state, uint32_t offset);
bool flip_rooms_hold(void);

#endif
