#ifndef LIB_MOD_ROLL_ROLL_H
#define LIB_MOD_ROLL_ROLL_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

typedef struct roll_label {
    uint16_t len;
    uint16_t reserved;
    char text[32];
} roll_label;

typedef struct roll_state {
    roll_label label;
} roll_state;

extern const ev_module roll_module;

#endif
