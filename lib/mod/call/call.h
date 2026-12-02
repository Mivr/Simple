#ifndef LIB_MOD_CALL_CALL_H
#define LIB_MOD_CALL_CALL_H

#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum { CALL_UNWRAP_COUNT = 16 };

typedef struct {
    uint64_t value;
} call_starts;

typedef struct {
    call_starts starts;
} call_state;

extern const ev_module call_module;
extern const ev_module call_unwrap_2_module;
extern const ev_module call_unwrap_3_module;
extern const ev_module call_unwrap_4_module;
extern const ev_module call_unwrap_5_module;
extern const ev_module call_unwrap_6_module;
extern const ev_module call_unwrap_7_module;
extern const ev_module call_unwrap_8_module;
extern const ev_module call_unwrap_9_module;
extern const ev_module call_unwrap_10_module;
extern const ev_module call_unwrap_11_module;
extern const ev_module call_unwrap_12_module;
extern const ev_module call_unwrap_13_module;
extern const ev_module call_unwrap_14_module;
extern const ev_module call_unwrap_15_module;
extern const ev_module call_unwrap_16_module;

#endif
