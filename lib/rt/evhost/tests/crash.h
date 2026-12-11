#ifndef LIB_RT_EVHOST_TESTS_CRASH_H
#define LIB_RT_EVHOST_TESTS_CRASH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evhost/tests/kit.h"

typedef struct crash_findings {
    bool reopened;
    bool states_match;
    uint32_t records;
    uint32_t outlets;
    uint32_t unsynced;
    uint32_t missing;
    uint32_t undelivered;
    uint32_t doubled;
    uint32_t effects_doubled;
    uint32_t again_first;
    uint32_t links_wrong;
    uint32_t unknown_early;
    uint32_t unknown_twice;
} crash_findings;

extern bool crash_links_in_group;

uint64_t crash_scenario_steps(void);
void crash_first_process(void);
void crash_second_process(crash_findings *findings);

#endif
