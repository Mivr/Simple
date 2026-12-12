#ifndef LIB_SIM_HOSTSIM_TESTS_ASKED_STEPS_H
#define LIB_SIM_HOSTSIM_TESTS_ASKED_STEPS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/sim/hostsim/hostsim.h"

enum { ASKED_STEP_RUN = 0, ASKED_STEP_SETTLE, ASKED_STEP_RESET, ASKED_STEP_RESTART, ASKED_STEP_TURN, ASKED_STEPS };

typedef struct asked_tally {
    uint32_t runs;
    uint32_t settles;
    uint32_t resets;
    uint32_t restarts;
    uint32_t turns;
    uint32_t gaps;
    int32_t code;
    uint32_t failed_step;
} asked_tally;

extern asked_tally asked_counted;
extern hostsim_gap asked_last_gap;

bool asked_fuzz_open(uint32_t owed, uint32_t period_s);
bool asked_fuzz_step(uint8_t step, uint8_t value);

#endif
