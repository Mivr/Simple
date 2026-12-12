#ifndef LIB_SIM_HOSTSIM_TESTS_WAKE_H
#define LIB_SIM_HOSTSIM_TESTS_WAKE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/sim/hostsim/hostsim.h"

enum {
    WAKE_TICK = EV_SCOPE_KINDS + 0,
    WAKE_WAKE = EV_SCOPE_KINDS + 1,
    WAKE_RECEIVED = EV_SCOPE_KINDS + 2,
    WAKE_REFUSED = EV_SCOPE_KINDS + 3,
    WAKE_CLOSED = EV_SCOPE_KINDS + 4,
    WAKE_SEND = EV_SCOPE_KINDS + 5,
    WAKE_ISSUER = EV_SCOPE_KINDS + 6
};

typedef struct wake_plan {
    uint32_t after_s;
    uint32_t refuse_at_s;
    bool every_tick;
    bool refuse;
    bool asked;
    uint8_t reserved[5];
} wake_plan;

extern hostsim wake_sim;
extern wake_plan wake_given;

bool wake_init(void);
uint64_t wake_ticks(void);

#endif
