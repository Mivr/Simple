#ifndef APPS_DEMO_EXIT_TESTS_EXIT_REOPEN_H
#define APPS_DEMO_EXIT_TESTS_EXIT_REOPEN_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/demo/exit/tests/exit_twice.h"

typedef enum exit_first_end { EXIT_FIRST_CLEAN = 0, EXIT_FIRST_TORN } exit_first_end;

typedef enum exit_die_mode { EXIT_DIE_BEFORE_DELIVERY = 0, EXIT_DIE_AFTER_PUSH } exit_die_mode;

typedef struct exit_reopen_findings {
    exit_crash_findings middle;
    exit_crash_findings last;
    bool second_fired;
    bool middle_started;
    uint32_t middle_pushed;
    uint32_t middle_stored;
    uint32_t unsettled;
    uint32_t middle_redelivered;
    uint32_t middle_wrong;
    uint32_t last_redelivery_wrong;
    uint64_t fsyncs_after_death;
} exit_reopen_findings;

void exit_reopen_first(exit_first_end end);
uint64_t exit_reopen_steps(void);
void exit_reopen(uint64_t second, exit_reopen_findings *found);
uint32_t exit_redelivery_points(uint64_t first);
void exit_redelivery_death(uint32_t point, exit_die_mode mode, exit_reopen_findings *found);
uint32_t exit_unsettled(uint32_t count);
bool exit_limit_applies(const exit_reopen_findings *found);

#endif
