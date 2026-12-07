#ifndef APPS_DEMO_EXIT_VARIANT_VARIANT_H
#define APPS_DEMO_EXIT_VARIANT_VARIANT_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

typedef struct variant_seen_state {
    uint64_t presents;
} variant_seen_state;

enum {
    VARIANT_REFUSING_COUNTER = 7,
    VARIANT_CHEATING_COUNTER = 9,
    VARIANT_RECEIVED_PAYLOAD_AT = 64,
    VARIANT_ADD_FIXED_BYTES = 24
};

extern const ev_module variant_plus_one_module;
extern const ev_module variant_undeclared_module;
extern const ev_module variant_stray_module;
extern const ev_module variant_raw_module;
extern const ev_module variant_seen_module;

extern const ev_application variant_plus_one_application;
extern const ev_application variant_undeclared_application;
extern const ev_application variant_stray_application;
extern const ev_application variant_raw_application;
extern const ev_application variant_waiting_outlet_application;
extern const ev_application variant_without_roll_route_application;
extern const ev_application variant_without_roll_route_consumed_application;

#endif
