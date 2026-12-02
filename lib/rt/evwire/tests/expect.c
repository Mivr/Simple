#include "lib/rt/evwire/tests/expect.h"

#include <stdint.h>

void expect_mode(ctest_t *test, const ev_application *application, evwire_mode mode, const expect_report *expect) {
    evwire_args args = {.application = application, .mode = mode};
    evwire_report report;
    CHECK_EQ_I64(test, evwire_check(&args, &report), expect->finding);
    CHECK_EQ_I64(test, report.finding, expect->finding);
    CHECK_EQ_U64(test, report.system, expect->system);
    CHECK_EQ_U64(test, report.subsystem, expect->subsystem);
    CHECK_EQ_U64(test, report.instance, expect->instance);
    CHECK_EQ_U64(test, report.kind, expect->kind);
    CHECK_EQ_U64(test, report.other, expect->other);
}

void expect_found(ctest_t *test, const ev_application *application, const expect_report *expect) {
    expect_mode(test, application, EVWIRE_STRICT, expect);
}

void expect_passes(ctest_t *test, const ev_application *application) {
    const expect_report clean = {EVWIRE_OK, EVWIRE_NONE, EVWIRE_NONE, EVWIRE_NONE, EVWIRE_NONE, EVWIRE_NONE};
    expect_mode(test, application, EVWIRE_STRICT, &clean);
    expect_mode(test, application, EVWIRE_BENCH, &clean);
}

evcat_rc expect_catalog_code(const evwire_report *report) {
    return report->catalog.result;
}
