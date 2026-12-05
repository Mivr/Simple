#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_devices/tests/view_devices_bench.h"

static const char bar_line[] = "Device 1 bar-1 | daisy | bar | pos 2 | serial XB000101 | memory 50000101 | in use 2025-06-01 to now\n";

static books_answered set_done(uint8_t outcome, uint8_t device, uint8_t added) {
    books_answered answered = devices_answered(VIEW_DEVICES_TOOL_SET, outcome);
    answered.device = device;
    answered.added = added;
    return answered;
}

static books_answered set_refused(uint8_t reason) {
    books_answered answered = devices_answered(VIEW_DEVICES_TOOL_SET, BOOKS_OUTCOME_REFUSED);
    answered.reason = reason;
    answered.device = 1;
    return answered;
}

static void t_an_added_device_is_named_and_described(ctest_t *test) {
    devices_device_seed second = {.label = "bar-2", .serial = "XB000102", .memory = "50000102", .vendor = BOOKS_VENDOR_DAISY,
                                  .register_kind = BOOKS_REGISTER_BAR, .mirror = BOOKS_MIRROR_POS, .pos_register = 3,
                                  .from = "2026-12-01"};
    books_answered answered = set_done(BOOKS_OUTCOME_DONE, 3, 1);
    CHECK(test, devices_november() && devices_device(&second) == 3);
    CHECK_EQ_STR(test, devices_says(&answered),
                 "Added device 3 bar-2.\n"
                 "Device 3 bar-2 | daisy | bar | pos 3 | serial XB000102 | memory 50000102 | in use 2026-12-01 to now\n");
}

static void t_a_changed_device_shows_its_new_days(ctest_t *test) {
    devices_device_seed closed = {.label = "door-1", .serial = "XD000201", .memory = "02000201", .vendor = BOOKS_VENDOR_DATECS,
                                  .register_kind = BOOKS_REGISTER_DOOR, .mirror = BOOKS_MIRROR_NONE, .from = "2026-02-01",
                                  .until = "2026-12-31"};
    books_answered answered = set_done(BOOKS_OUTCOME_DONE, 1, 0);
    CHECK(test, devices_open() && devices_device(&closed) == 1);
    CHECK_EQ_STR(test, devices_says(&answered),
                 "Changed device 1.\nDevice 1 door-1 | datecs | door | not mirrored | serial XD000201 | memory 02000201 | "
                 "in use 2026-02-01 to 2026-12-31\n");
}

static void t_an_unchanged_device_is_shown_again(ctest_t *test) {
    books_answered answered = set_done(BOOKS_OUTCOME_UNCHANGED, 1, 0);
    CHECK(test, devices_november());
    CHECK_EQ_STR(test, devices_says(&answered), "Unchanged.\nDevice 1 bar-1 | daisy | bar | pos 2 | serial XB000101 | memory 50000101 | "
                                                "in use 2025-06-01 to now\n");
    CHECK(test, strncmp(devices_says(&answered), "Unchanged.\n", 11) == 0 && strstr(devices_says(&answered), bar_line) != NULL);
}

static void t_a_device_without_memory_or_label_is_still_shown(ctest_t *test) {
    devices_device_seed bare = {.label = "x", .serial = "X1", .vendor = BOOKS_VENDOR_OTHER, .register_kind = BOOKS_REGISTER_OTHER,
                                .mirror = BOOKS_MIRROR_NONE, .from = "2026-02-01"};
    books_answered answered = set_done(BOOKS_OUTCOME_DONE, 1, 1);
    CHECK(test, devices_open() && devices_device(&bare) == 1);
    devices_book()->devices[0].label_len = 0;
    devices_book()->devices[0].vendor = 9;
    CHECK_EQ_STR(test, devices_says(&answered),
                 "Added device 1 device 1.\nDevice 1 device 1 | other | other | not mirrored | serial X1 | memory none | "
                 "in use 2026-02-01 to now\n");
}

static void t_a_refusal_names_a_label_or_a_serial_already_used(ctest_t *test) {
    books_answered label = set_refused(0);
    books_answered serial = set_refused(0);
    label.refusal = VIEW_DEVICES_REFUSAL_LABEL_TAKEN;
    label.subject = 2;
    serial.refusal = VIEW_DEVICES_REFUSAL_SERIAL_TAKEN;
    serial.subject = 2;
    CHECK(test, devices_november());
    CHECK(test, devices_error_is(&label, "door-1", "Refused: door-1 is already used by device 2; nothing changed.\n"));
    CHECK(test, devices_error_is(&serial, "XD000201",
                                 "Refused: serial XD000201 is device 2 on those days; set to_date on device 2 first. Nothing changed.\n"));
}

static void t_a_refusal_from_the_book_uses_the_old_words(ctest_t *test) {
    static const struct { uint8_t reason; const char *words; } rows[] = {
        {BOOKS_FISCAL_REJECT_FIXED, "Refused: serial, fiscal memory, vendor, mirror and register cannot change; add the device "
                                    "again from the first of a month. Nothing changed.\n"},
        {BOOKS_FISCAL_REJECT_BAD_DATE, "Refused: to_date is before from_date; nothing changed.\n"},
        {BOOKS_FISCAL_REJECT_FULL, "Refused: the list of fiscal devices is full (8); nothing changed.\n"},
        {BOOKS_FISCAL_REJECT_BAD_FIELD, "Refused: the device is not valid (a field outside its limits); nothing changed.\n"},
        {BOOKS_FISCAL_REJECT_UNKNOWN, "Refused: device 1 is not known; nothing changed.\n"},
        {BOOKS_FISCAL_REJECT_BAD_AMOUNT, "Refused: a figure is above 100000000 in size; nothing changed.\n"},
        {BOOKS_FISCAL_REJECT_NOT_ACTIVE, "Refused: bar-1 was not in use in 2026-11; nothing changed.\n"},
        {BOOKS_FISCAL_REJECT_CLOSED, "Refused: 2026-11 is closed; reopen it first. Nothing changed.\n"},
        {0, "Refused: the change is not valid (reason 0); nothing changed.\n"},
        {77, "Refused: the change is not valid (reason 77); nothing changed.\n"},
    };
    CHECK(test, devices_november());
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        books_answered answered = set_refused(rows[index].reason);
        answered.month_day = devices_day("2026-11-01");
        bool is_error = false;
        CHECK_EQ_STR(test, devices_text(&answered, &is_error), rows[index].words);
        CHECK(test, is_error);
    }
}

static void t_a_write_is_not_an_error_and_a_refusal_is(ctest_t *test) {
    books_answered done = set_done(BOOKS_OUTCOME_DONE, 1, 0);
    books_answered same = set_done(BOOKS_OUTCOME_UNCHANGED, 1, 0);
    bool is_error = true;
    CHECK(test, devices_november());
    CHECK(test, devices_text(&done, &is_error) != NULL && !is_error);
    is_error = true;
    CHECK(test, devices_text(&same, &is_error) != NULL && !is_error);
}

CTEST_SUITE("view_devices_set",
    {"an_added_device_is_named_and_described", t_an_added_device_is_named_and_described},
    {"a_changed_device_shows_its_new_days", t_a_changed_device_shows_its_new_days},
    {"an_unchanged_device_is_shown_again", t_an_unchanged_device_is_shown_again},
    {"a_device_without_memory_or_label_is_still_shown", t_a_device_without_memory_or_label_is_still_shown},
    {"a_refusal_names_a_label_or_a_serial_already_used", t_a_refusal_names_a_label_or_a_serial_already_used},
    {"a_refusal_from_the_book_uses_the_old_words", t_a_refusal_from_the_book_uses_the_old_words},
    {"a_write_is_not_an_error_and_a_refusal_is", t_a_write_is_not_an_error_and_a_refusal_is})
