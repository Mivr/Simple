#ifndef LIB_RT_EVSTEP_TESTS_BULK_H
#define LIB_RT_EVSTEP_TESTS_BULK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evstep/tests/kit.h"

enum {
    BULK_GO = EV_SCOPE_KINDS + 0,
    BULK_HAND_INSTANCE = 0,
    BULK_KEEP_INSTANCE = 1,
    BULK_LATE_INSTANCE = 2,
    BULK_STATES = 3,
    BULK_KEEP_STATE = 0,
    BULK_LATE_STATE = 1,
    BULK_FAR_STATE = 2,
    BULK_PAGE = 4096,
    BULK_OWNED_AT = 2 * BULK_PAGE - 3,
    BULK_OWNED_BYTES = 13,
    BULK_EDITS = 2
};

typedef enum bulk_writer { BULK_BY_HANDLER = 0, BULK_BY_FOLD = 1 } bulk_writer;

typedef struct bulk_state {
    unsigned char *bytes;
    uint32_t count;
} bulk_state;

typedef struct bulk_write {
    uint16_t state;
    uint32_t offset;
    unsigned char mask;
} bulk_write;

typedef struct bulk_layout {
    bulk_state states[BULK_STATES];
    const ev_application *application;
} bulk_layout;

extern const bulk_layout bulk_large;
extern const bulk_layout bulk_small;

lab_kit *bulk_open(const bulk_layout *layout);
void bulk_prepare(lab_kit *kit, uint64_t seq);
void bulk_arm(bulk_writer writer, const bulk_write *write);
unsigned char bulk_initial_byte(uint32_t offset);
bool bulk_refused_by(const lab_kit *kit, evstep_rc result, uint16_t instance);

#endif
