#ifndef LIB_RT_EVWIRE_TESTS_EXPECT_H
#define LIB_RT_EVWIRE_TESTS_EXPECT_H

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

void expect_mode(ctest_t *test, const ev_application *application, evwire_mode mode, const expect_report *expect);
void expect_found(ctest_t *test, const ev_application *application, const expect_report *expect);
evcat_rc expect_catalog_code(const evwire_report *report);
void expect_passes(ctest_t *test, const ev_application *application);

#endif
