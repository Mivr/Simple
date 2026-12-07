#ifndef LIB_RT_EVPLAN_TESTS_EXPECT_H
#define LIB_RT_EVPLAN_TESTS_EXPECT_H

#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"

typedef struct expect_report {
    evwire_finding finding;
    uint16_t system;
    uint16_t subsystem;
    uint16_t instance;
    uint16_t kind;
    uint16_t other;
    uint64_t bytes;
    uint64_t limit;
} expect_report;

void expect_result(ctest_t *test, const ev_application *application, evwire_mode mode, evplan_rc result);
void expect_refused(ctest_t *test, const ev_application *application, evplan_rc result, const expect_report *expect);
void evplan_expect_wiring_passes(ctest_t *test, const ev_application *application, evwire_mode mode);
void expect_plan_empty(ctest_t *test, const evplan *plan);

#endif
