#ifndef LIB_MOD_ROLL_CATALOG_ROLL_CATALOG_H
#define LIB_MOD_ROLL_CATALOG_ROLL_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum { ROLL_PRESENT_BYTES = 16, ROLL_PRESENT_SYSTEM_MAX = 16, ROLL_PRESENT_LABEL_MAX = 32 };

typedef struct roll_present {
    uint64_t starts;
    uint16_t system;
    uint16_t base;
    uint16_t label_bytes;
    uint16_t reserved;
} roll_present;

_Static_assert(sizeof(roll_present) == ROLL_PRESENT_BYTES, "roll.present has a 16-byte fixed part");
_Static_assert(offsetof(roll_present, system) == 8, "system is at byte 8");
_Static_assert(offsetof(roll_present, base) == 10, "base is at byte 10");
_Static_assert(offsetof(roll_present, label_bytes) == 12, "label_bytes is at byte 12");
_Static_assert(offsetof(roll_present, reserved) == 14, "reserved is at byte 14");

extern const ev_entry roll_present_entry;
extern const ev_catalog roll_library;

#endif
