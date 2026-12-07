#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/convert/books/tests/books_build.h"
#include "tools/convert/books/tests/books_kit.h"

enum { SMALL_GROUP = 2048, READINGS = 8 };

static void log_readings(void) {
    static const build_texts texts = {"Supplier of the night", "INV-0042", "BG123456789", "a reading note", NULL, NULL,
                                      NULL};
    for (uint32_t index = 1; index <= READINGS; index++) {
        build_file(index, index, "invoices/one.pdf", "drive-one");
        build_reading(index, index, &texts);
    }
}

static void t_the_fuzz_group_holds_its_most_events(ctest_t *test) {
    CHECK(test, convert_books_kit_fuzz_need() <= KIT_FUZZ_GROUP_BYTES);
}

static void t_an_output_past_the_bound_is_seen(ctest_t *test) {
    static convert_report report;
    CHECK(test, convert_books_kit_reset());
    log_readings();
    CHECK_EQ_I64(test, kit_direct_convert(&report), CONVERT_OK);
    CHECK(test, convert_books_kit_fuzz_fits(&report, kit_direct_read()));
    report.deliveries = KIT_FUZZ_EVENTS + 1u - report.events;
    CHECK(test, !convert_books_kit_fuzz_fits(&report, 0));
    report.deliveries = 0;
    convert_books_kit_records[0].bytes = KIT_FUZZ_EVENT_BYTES + 1u;
    CHECK(test, !convert_books_kit_fuzz_fits(&report, 1));
}

static void t_the_fuzz_group_is_only_for_the_fuzz(ctest_t *test) {
    CHECK(test, convert_books_kit_reset());
    CHECK(test, convert_books_kit_group() > KIT_FUZZ_GROUP_BYTES);
    convert_books_kit_use_group(KIT_FUZZ_GROUP_BYTES);
    CHECK_EQ_U64(test, convert_books_kit_group(), KIT_FUZZ_GROUP_BYTES);
    CHECK(test, convert_books_kit_reset());
    CHECK(test, convert_books_kit_group() > KIT_FUZZ_GROUP_BYTES);
}

static void t_an_output_past_the_group_is_refused(ctest_t *test) {
    static convert_report report;
    CHECK(test, convert_books_kit_reset());
    log_readings();
    CHECK_EQ_I64(test, kit_direct_convert(&report), CONVERT_OK);
    CHECK(test, report.events > 0);
    CHECK(test, convert_books_kit_reset());
    convert_books_kit_use_group(SMALL_GROUP);
    log_readings();
    CHECK_EQ_I64(test, kit_direct_convert(&report), CONVERT_FULL);
}

CTEST_SUITE("books_convert_group", {"the_fuzz_group_holds_its_most_events", t_the_fuzz_group_holds_its_most_events},
            {"an_output_past_the_bound_is_seen", t_an_output_past_the_bound_is_seen},
            {"the_fuzz_group_is_only_for_the_fuzz", t_the_fuzz_group_is_only_for_the_fuzz},
            {"an_output_past_the_group_is_refused", t_an_output_past_the_group_is_refused})
