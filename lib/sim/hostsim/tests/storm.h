#ifndef LIB_SIM_HOSTSIM_TESTS_STORM_H
#define LIB_SIM_HOSTSIM_TESTS_STORM_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/sim/hostsim/tests/fixture.h"

enum { STORM_STARTS = 32, STORM_UNAVAILABLE = 503, STORM_LIMITED = 429 };

typedef struct storm_starts {
    uint64_t seconds[STORM_STARTS];
    uint64_t ended[STORM_STARTS];
    uint32_t count;
    uint32_t seen;
    uint32_t ends;
    uint32_t fetches;
} storm_starts;

typedef struct storm_calls {
    const char *token;
    uint64_t first_s;
    uint64_t every_s;
    uint32_t count;
} storm_calls;

extern storm_starts storm_log;

bool storm_serving(void);
uint32_t storm_failing(uint16_t status, uint32_t retry_after_s, uint32_t times);
uint64_t storm_seconds(void);
void storm_note(void);
bool storm_run(uint64_t seconds, const storm_calls *calls);
bool storm_turn_to_age(uint32_t age_s);
uint64_t storm_gap(uint32_t index);

#endif
