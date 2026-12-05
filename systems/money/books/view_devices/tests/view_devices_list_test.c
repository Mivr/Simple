#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_devices/tests/view_devices_bench.h"

static const char list_example[] =
    "Devices: 2.\n"
    "Device 1 bar-1 | daisy | bar | pos 2 | serial XB000101 | memory 50000101 | in use 2025-06-01 to now\n"
    "  2026-10: payments printed (file 1290, checked), vat printed (file 1291, checked)\n"
    "  2026-11: payments missing, vat printed (file 1403, 2 figures to check)\n"
    "  2026-12: payments missing, vat missing\n"
    "Device 2 door-1 | datecs | door | not mirrored | serial XD000201 | memory 02000201 | in use 2026-02-01 to now\n"
    "  2026-10: payments Z sum Z 160-190 (31), vat Z sum Z 160-190 (31)\n"
    "  2026-11: payments Z sum Z 191-220 (30), vat Z sum Z 191-220 (30)\n"
    "  2026-12: payments missing, vat missing\n";

static void t_the_last_three_months_of_every_device_are_listed(ctest_t *test) {
    books_answered answered = devices_read(VIEW_DEVICES_TOOL_LIST, "2026-12-01", false);
    CHECK(test, devices_november());
    CHECK_EQ_STR(test, devices_says(&answered), list_example);
}

static void t_a_given_month_lists_that_month_only(ctest_t *test) {
    books_answered answered = devices_read(VIEW_DEVICES_TOOL_LIST, "2026-10-01", true);
    CHECK(test, devices_november());
    CHECK_EQ_STR(test, devices_says(&answered),
                 "Devices: 2.\n"
                 "Device 1 bar-1 | daisy | bar | pos 2 | serial XB000101 | memory 50000101 | in use 2025-06-01 to now\n"
                 "  2026-10: payments printed (file 1290, checked), vat printed (file 1291, checked)\n"
                 "Device 2 door-1 | datecs | door | not mirrored | serial XD000201 | memory 02000201 | in use 2026-02-01 to now\n"
                 "  2026-10: payments Z sum Z 160-190 (31), vat Z sum Z 160-190 (31)\n");
}

static void t_a_month_before_a_device_started_is_not_in_use(ctest_t *test) {
    books_answered answered = devices_read(VIEW_DEVICES_TOOL_LIST, "2026-01-01", true);
    CHECK(test, devices_november());
    CHECK_EQ_STR(test, devices_says(&answered),
                 "Devices: 2.\n"
                 "Device 1 bar-1 | daisy | bar | pos 2 | serial XB000101 | memory 50000101 | in use 2025-06-01 to now\n"
                 "  2026-01: payments missing, vat missing\n"
                 "Device 2 door-1 | datecs | door | not mirrored | serial XD000201 | memory 02000201 | in use 2026-02-01 to now\n"
                 "  2026-01: not in use\n");
}

static void t_no_device_lists_only_the_count(ctest_t *test) {
    books_answered answered = devices_read(VIEW_DEVICES_TOOL_LIST, "2026-12-01", false);
    CHECK(test, devices_open());
    CHECK_EQ_STR(test, devices_says(&answered), "Devices: 0.\n");
}

static void t_a_waiver_of_the_month_turns_missing_into_waived(ctest_t *test) {
    books_answered answered = devices_read(VIEW_DEVICES_TOOL_LIST, "2026-12-01", true);
    CHECK(test, devices_november());
    CHECK(test, devices_waive("2026-12-01", 0, BOOKS_REPORT_BOTH));
    CHECK(test, strstr(devices_says(&answered), "  2026-12: payments waived, vat waived\n") != NULL);
}

static void t_a_waiver_of_one_report_waives_that_report(ctest_t *test) {
    books_answered answered = devices_read(VIEW_DEVICES_TOOL_LIST, "2026-12-01", true);
    CHECK(test, devices_november() && devices_waive("2026-12-01", DEVICES_BAR, BOOKS_REPORT_VAT));
    CHECK(test, strstr(devices_says(&answered), "  2026-12: payments missing, vat waived\n") != NULL);
}

static void t_a_waiver_of_one_device_leaves_the_other(ctest_t *test) {
    books_answered answered = devices_read(VIEW_DEVICES_TOOL_LIST, "2026-12-01", true);
    CHECK(test, devices_november() && devices_waive("2026-12-01", DEVICES_DOOR, BOOKS_REPORT_BOTH));
    CHECK(test, strstr(devices_says(&answered), "  2026-12: payments missing, vat missing\nDevice 2") != NULL);
    CHECK(test, strstr(devices_says(&answered), "  2026-12: payments waived, vat waived\n") != NULL);
}

static void t_both_currencies_and_sources_are_joined(ctest_t *test) {
    devices_report_seed printed = {.device = DEVICES_DOOR, .kind = BOOKS_REPORT_PAYMENTS, .source = BOOKS_REPORT_PRINTED,
                                   .month = "2026-11-01", .file = 0, .review = 5, .currency = 975};
    devices_report_seed zsum_leva = {.device = DEVICES_DOOR, .kind = BOOKS_REPORT_PAYMENTS, .source = BOOKS_REPORT_ZSUM,
                                     .month = "2026-11-01", .currency = 975};
    books_answered answered = devices_read(VIEW_DEVICES_TOOL_LIST, "2026-11-01", true);
    CHECK(test, devices_november() && devices_report(&printed) && devices_report(&zsum_leva));
    CHECK(test, strstr(devices_says(&answered),
                       "  2026-11: payments printed (journal, 2 figures to check) in BGN and Z sum Z 191-220 (30) and Z sum, "
                       "no Z reports in BGN, vat Z sum Z 191-220 (30)\n") != NULL);
}

static bool same_text_for(const char *first_day, bool first_given, const char *second_day, bool second_given) {
    static char kept[4096];
    books_answered first = devices_read(VIEW_DEVICES_TOOL_LIST, first_day, first_given);
    books_answered second = devices_read(VIEW_DEVICES_TOOL_LIST, second_day, second_given);
    snprintf(kept, sizeof kept, "%s", devices_says(&first));
    return strcmp(kept, devices_says(&second)) == 0;
}

static void t_a_day_inside_a_month_lists_as_the_month_it_is_in(ctest_t *test) {
    CHECK(test, devices_november());
    CHECK(test, same_text_for("2026-11-01", false, "2026-11-15", false));
    CHECK(test, same_text_for("2026-11-01", true, "2026-11-30", true));
}

CTEST_SUITE("view_devices_list",
    {"the_last_three_months_of_every_device_are_listed", t_the_last_three_months_of_every_device_are_listed},
    {"a_given_month_lists_that_month_only", t_a_given_month_lists_that_month_only},
    {"a_month_before_a_device_started_is_not_in_use", t_a_month_before_a_device_started_is_not_in_use},
    {"no_device_lists_only_the_count", t_no_device_lists_only_the_count},
    {"a_waiver_of_the_month_turns_missing_into_waived", t_a_waiver_of_the_month_turns_missing_into_waived},
    {"a_waiver_of_one_report_waives_that_report", t_a_waiver_of_one_report_waives_that_report},
    {"a_waiver_of_one_device_leaves_the_other", t_a_waiver_of_one_device_leaves_the_other},
    {"a_day_inside_a_month_lists_as_the_month_it_is_in", t_a_day_inside_a_month_lists_as_the_month_it_is_in},
    {"both_currencies_and_sources_are_joined", t_both_currencies_and_sources_are_joined})
