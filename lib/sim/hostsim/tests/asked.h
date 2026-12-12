#ifndef LIB_SIM_HOSTSIM_TESTS_ASKED_H
#define LIB_SIM_HOSTSIM_TESTS_ASKED_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evdecl/evdecl.h"

typedef struct asked_state {
    uint32_t wake_s;
    uint32_t owed;
    uint32_t left_s;
    uint32_t acts;
} asked_state;

typedef struct asked_plan {
    uint32_t owed;
    uint32_t period_s;
    bool forget;
    uint8_t reserved[7];
} asked_plan;

extern asked_plan asked_given;
extern asked_state asked_desk;
extern const ev_module asked_module;
extern const clockwake_probe asked_probe;

clockwake_need asked_need_of(const asked_state *state);

#endif
