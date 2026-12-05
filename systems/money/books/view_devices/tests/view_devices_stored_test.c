#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_devices/tests/view_devices_bench.h"

static void t_a_count_past_the_cap_lists_only_the_held_devices(ctest_t *test) {
    books_answered answered = devices_read(VIEW_DEVICES_TOOL_LIST, "2026-11-01", true);
    const char *text = NULL;
    CHECK(test, devices_open());
    devices_book()->n_devices = UINT32_MAX;
    text = devices_says(&answered);
    CHECK(test, strncmp(text, "Devices: 8.\n", 12) == 0);
    CHECK(test, strstr(text, "Device 8 device 8 | other | other | not mirrored | serial  | memory none | in use 1970-01-01 to now\n") != NULL);
    CHECK(test, strstr(text, "Device 9") == NULL);
}

static void t_a_length_past_its_room_shows_the_room(ctest_t *test) {
    books_answered answered = devices_read(VIEW_DEVICES_TOOL_LIST, "2026-11-01", true);
    devices_device_seed bar = {.label = "abcdefghijklmnop", .serial = "SERIAL0123456789", .memory = "MEMORY0123456789", .vendor = 1,
                               .register_kind = BOOKS_REGISTER_BAR, .mirror = BOOKS_MIRROR_NONE, .from = "2026-02-01"};
    CHECK(test, devices_open() && devices_device(&bar) == 1);
    devices_book()->devices[0].label_len = 255;
    devices_book()->devices[0].serial_len = 255;
    devices_book()->devices[0].memory_len = 255;
    CHECK(test, strstr(devices_says(&answered),
                       "Device 1 abcdefghijklmnop | datecs | bar | not mirrored | serial SERIAL0123456789 | memory MEMORY0123456789 | "
                       "in use 2026-02-01 to now\n") != NULL);
}

static void t_a_report_count_past_the_cap_and_a_full_review_byte_are_shown(ctest_t *test) {
    devices_report_seed seed = {.device = DEVICES_BAR, .kind = BOOKS_REPORT_PAYMENTS, .month = "2026-11-01", .review = 31};
    books_answered answered = devices_read(VIEW_DEVICES_TOOL_MONTH, "2026-11-01", true);
    const char *text = NULL;
    CHECK(test, devices_november() && devices_report(&seed));
    devices_book()->n_reports = UINT32_MAX;
    devices_book()->reports[0].review = 255;
    text = devices_says(&answered);
    CHECK(test, strstr(text, "Figures waiting for a person's check: ") != NULL);
    CHECK(test, strstr(text, "payments: cash, card, other, total, storno") != NULL);
}

static void t_extreme_figures_print_as_the_old_tool_printed_them(ctest_t *test) {
    books_answered answered = devices_read(VIEW_DEVICES_TOOL_MONTH, "2026-11-01", true);
    const char *text = NULL;
    CHECK(test, devices_november());
    for (uint32_t index = 0; index < devices_book()->n_reports; index++) {
        devices_book()->reports[index].amounts[FISCAL_PAY_CASH] = INT64_MIN;
        devices_book()->reports[index].amounts[FISCAL_PAY_CARD] = INT64_MAX;
        devices_book()->reports[index].rates[FISCAL_GROUP_G] = UINT16_MAX;
    }
    text = devices_says(&answered);
    CHECK(test, strstr(text, "Fiscal reports 2026-11: ") == text);
    CHECK(test, strstr(text, "payments: cash -92233720368547758.08, card 92233720368547758.07") != NULL);
    CHECK(test, strstr(text, "G 0.00 at 655.35 %, VAT") != NULL);
}

static void t_a_waiver_row_of_another_kind_is_not_a_waiver(ctest_t *test) {
    books_answered answered = devices_read(VIEW_DEVICES_TOOL_LIST, "2026-12-01", true);
    CHECK(test, devices_november() && devices_waive("2026-12-01", DEVICES_BAR, BOOKS_REPORT_PAYMENTS));
    devices_months()->marks[0].action = BOOKS_MARK_CONFIRM;
    CHECK(test, strstr(devices_says(&answered), "  2026-12: payments missing, vat missing\nDevice 2") != NULL);
    devices_months()->marks[0].action = BOOKS_MARK_WITHDRAW;
    CHECK(test, strstr(devices_says(&answered), "  2026-12: payments missing, vat missing\nDevice 2") != NULL);
}

CTEST_SUITE("view_devices_stored",
    {"a_count_past_the_cap_lists_only_the_held_devices", t_a_count_past_the_cap_lists_only_the_held_devices},
    {"a_length_past_its_room_shows_the_room", t_a_length_past_its_room_shows_the_room},
    {"a_report_count_past_the_cap_and_a_full_review_byte_are_shown", t_a_report_count_past_the_cap_and_a_full_review_byte_are_shown},
    {"extreme_figures_print_as_the_old_tool_printed_them", t_extreme_figures_print_as_the_old_tool_printed_them},
    {"a_waiver_row_of_another_kind_is_not_a_waiver", t_a_waiver_row_of_another_kind_is_not_a_waiver})
