#ifndef LIB_MOD_CALL_CALL_H
#define LIB_MOD_CALL_CALL_H

#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum { CALL_UNWRAP_COUNT = 16 };

typedef struct call_starts {
    uint64_t value;
} call_starts;

typedef struct call_state {
    call_starts starts;
} call_state;

extern const ev_module call_module;
extern const ev_module call_2_module;
extern const ev_module call_3_module;
extern const ev_module call_4_module;
extern const ev_module call_5_module;
extern const ev_module call_6_module;
extern const ev_module call_7_module;
extern const ev_module call_8_module;
extern const ev_module call_9_module;
extern const ev_module call_10_module;
extern const ev_module call_11_module;
extern const ev_module call_12_module;
extern const ev_module call_13_module;
extern const ev_module call_14_module;
extern const ev_module call_15_module;
extern const ev_module call_16_module;

#endif
