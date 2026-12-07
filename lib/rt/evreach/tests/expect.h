#ifndef LIB_RT_EVREACH_TESTS_EXPECT_H
#define LIB_RT_EVREACH_TESTS_EXPECT_H

#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evwire/evwire.h"

typedef struct expect_report {
    evwire_finding finding;
    uint16_t system;
    uint16_t subsystem;
    uint16_t instance;
    uint16_t kind;
    uint16_t other;
} expect_report;

void evreach_expect_mode(ctest_t *test, const ev_application *application, evwire_mode mode, const expect_report *expect);
void evreach_expect_found(ctest_t *test, const ev_application *application, const expect_report *expect);
void evreach_expect_passes(ctest_t *test, const ev_application *application);
void expect_wiring_passes(ctest_t *test, const ev_application *application, evwire_mode mode);
evwire_report expect_report_of(const ev_application *application, evwire_mode mode);

#endif
