#include <stdio.h>

#include "ctest/ctest.h"
#include "tools/parity/cases/calendar/calcase_bundle.h"
#include "tools/parity/cases/calendar/calcase_coverage.h"
#include "tools/parity/cases/calendar/calcase_goldens.h"

typedef struct expectation {
    const char *group;
    const char *case_id;
    const char *needle;
} expectation;

static const expectation conformance_texts[] = {
    {"conformance",
     "calendar-conformance",
     "\"brand\":\"Testclub\",\"kind\":\"party\",\"sold_out\":false,\"url\":\"https://club.example.com/e/conformance-night\""},
    {"conformance",
     "calendar-conformance",
     "1 event on the night of 2028-01-15 (local time).\\n2028-01-15 22:00-06:00 Conformance Night | series: Conformance Series"},
    {"conformance", "calendar-conformance", "1 series.\\nConformance Series | upcoming: 1 | id: 00000000-0000-0000-0000-0000c0f05e51\\n"},
    {"conformance", "calendar-conformance", "unknown brand"},
    {"empty", "empty-calendar", "{\"now_utc\":\"2026-12-05T20:00:00Z\",\"count\":0,\"events\":[]}"},
    {"empty", "empty-calendar", "0 series.\\n"},
    {"empty", "empty-calendar", "list_series takes no arguments"},
    {"bad", "bad-name", "the calendar holds text that is not valid UTF-8"},
    {"lists", "calendar-tools-list", "{\"name\":\"calendar\",\"title\":\"Calendar\""},
};

static bool in_transcript(const expectation *row) {
    core_str_t bundle;
    calcase_block block;
    core_str_t wanted = core_str_from_cstr(row->case_id);
    if (!calcase_golden_of(row->group, &bundle) || !calcase_bundle_find(bundle, wanted, &block)) {
        return false;
    }
    return calcase_coverage_has(block.transcript, core_str_from_cstr(row->needle));
}

static void check_rows(ctest_t *test, const expectation *rows, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (!in_transcript(&rows[index])) {
            fprintf(stderr, "missing in %s: %s\n", rows[index].case_id, rows[index].needle);
        }
        CHECK(test, in_transcript(&rows[index]));
    }
}

static void t_calendar_replies_are_the_conformance_texts(ctest_t *test) {
    check_rows(test, conformance_texts, sizeof conformance_texts / sizeof conformance_texts[0]);
}

CTEST_SUITE("calcase_golden",
            {"calendar_replies_are_the_conformance_texts", t_calendar_replies_are_the_conformance_texts})
