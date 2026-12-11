#include <stdio.h>

#include "ctest/ctest.h"
#include "tools/parity/cases/icash/iccase_idle.h"

enum { LEAST_EXCHANGES = 10, LEAST_PAIRS = 1, MOST_BYTES = 16777216 };

static iccase_idle_work work;

static void t_idle_quarter_hour_records_and_bytes(ctest_t *test) {
    iccase_idle_figure figure;
    iccase_windows windows;
    CHECK_EQ_I64(test, iccase_idle_measure(&work, &iccase_idle_quarter, &figure), ICCASE_NEW_OK);
    fprintf(stderr, "a quarter hour idle with iCash: %llu bytes, %llu records (%llu of Outside), %llu exchanges\n",
            (unsigned long long)figure.file_bytes, (unsigned long long)figure.records,
            (unsigned long long)figure.outside_records, (unsigned long long)figure.exchanges);
    CHECK(test, figure.exchanges >= LEAST_EXCHANGES);
    CHECK(test, figure.file_bytes > 0 && figure.file_bytes < MOST_BYTES);
    CHECK(test, figure.records > figure.outside_records && figure.outside_records > 0);
    CHECK_EQ_I64(test, figure.raw, ICCASE_SCAN_CLEAN);
    CHECK_EQ_I64(test, figure.lake, ICCASE_SCAN_CLEAN);
    iccase_windows_check(core_buf_str(&work.run.exchanges), &windows);
    CHECK(test, windows.pairs >= LEAST_PAIRS);
    CHECK_EQ_U64(test, windows.gaps, 0);
    CHECK_EQ_U64(test, windows.unread, 0);
}

CTEST_SUITE("icash_idle", {"idle_quarter_hour_records_and_bytes", t_idle_quarter_hour_records_and_bytes})
