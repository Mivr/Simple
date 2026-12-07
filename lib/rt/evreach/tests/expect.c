#include "lib/rt/evreach/tests/expect.h"

#include <stdint.h>
#include <string.h>

#include "lib/rt/evreach/evreach.h"

evwire_report expect_report_of(const ev_application *application, evwire_mode mode) {
    evwire_args args = {.application = application, .mode = mode};
    evwire_report report;
    memset(&report, 0x5A, sizeof report);
    (void)evreach_check(&args, &report);
    return report;
}

void expect_wiring_passes(ctest_t *test, const ev_application *application, evwire_mode mode) {
    evwire_args args = {.application = application, .mode = mode};
    CHECK_EQ_I64(test, evwire_check(&args, NULL), EVWIRE_OK);
}

void evreach_expect_mode(ctest_t *test, const ev_application *application, evwire_mode mode, const expect_report *expect) {
    evwire_args args = {.application = application, .mode = mode};
    evwire_report report;
    expect_wiring_passes(test, application, mode);
    CHECK_EQ_I64(test, evreach_check(&args, &report), expect->finding);
    CHECK_EQ_I64(test, report.finding, expect->finding);
    CHECK_EQ_U64(test, report.system, expect->system);
    CHECK_EQ_U64(test, report.subsystem, expect->subsystem);
    CHECK_EQ_U64(test, report.instance, expect->instance);
    CHECK_EQ_U64(test, report.kind, expect->kind);
    CHECK_EQ_U64(test, report.other, expect->other);
}

void evreach_expect_found(ctest_t *test, const ev_application *application, const expect_report *expect) {
    evreach_expect_mode(test, application, EVWIRE_STRICT, expect);
}

void evreach_expect_passes(ctest_t *test, const ev_application *application) {
    const expect_report clean = {EVWIRE_OK, EVWIRE_NONE, EVWIRE_NONE, EVWIRE_NONE, EVWIRE_NONE, EVWIRE_NONE};
    evreach_expect_mode(test, application, EVWIRE_STRICT, &clean);
    evreach_expect_mode(test, application, EVWIRE_BENCH, &clean);
}
