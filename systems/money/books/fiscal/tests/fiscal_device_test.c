#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/fiscal/tests/fiscal_bench.h"

static int32_t november(void) {
    return bench_month("2026-11");
}

static books_fiscal_device_set bar_till(void) {
    bench_spec spec = {"bar-1", "XB000101", BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS, bench_month("2026-06")};
    return bench_device(&spec);
}

static books_fiscal_device_set door_journal(void) {
    bench_spec spec = {"door-1", "XD000201", BOOKS_REGISTER_DOOR, BOOKS_MIRROR_NONE, bench_month("2026-02")};
    return bench_device(&spec);
}

static books_fiscal_device_set made(const char *label, const char *serial, uint8_t register_kind, uint8_t mirror) {
    bench_spec spec = {label, serial, register_kind, mirror, november()};
    return bench_device(&spec);
}

static bool open_with_bar_till(bool direct) {
    books_fiscal_device_set till = bar_till();
    return (direct ? fiscal_bench_open_direct() : fiscal_bench_open()) && bench_add_device(&till);
}

static uint8_t serial_device(const char *serial, int32_t day) {
    const books_fiscal_device_set *found = fiscal_device_by_serial(fiscal_bench_book(), core_str_from_cstr(serial), day);
    return found == NULL ? 0 : found->device;
}

static uint8_t outcome_of(const books_fiscal_device_set *device) {
    return bench_device_outcome(device);
}

static void t_new_devices_get_the_next_ids(ctest_t *test) {
    books_fiscal_device_set door = door_journal();
    CHECK(test, open_with_bar_till(false));
    CHECK_EQ_U64(test, outcome_of(&door), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, fiscal_bench_book()->n_devices, 2);
    CHECK_EQ_U64(test, fiscal_device(fiscal_bench_book(), 1)->device, 1);
    CHECK_EQ_U64(test, fiscal_device(fiscal_bench_book(), 2)->device, 2);
    CHECK_EQ_U64(test, fiscal_device(fiscal_bench_book(), 2)->mirror, BOOKS_MIRROR_NONE);
    CHECK_EQ_U64(test, fiscal_device(fiscal_bench_book(), 1)->pos_register, BENCH_POS_REGISTER);
}

static void t_kinds_outside_their_sets_are_bad_fields(ctest_t *test) {
    books_fiscal_device_set device = door_journal();
    CHECK(test, open_with_bar_till(true));
    device.register_kind = 4;
    CHECK_EQ_U64(test, outcome_of(&device), BOOKS_FISCAL_REJECT_BAD_FIELD);
    device = door_journal();
    device.vendor = 0;
    CHECK_EQ_U64(test, outcome_of(&device), BOOKS_FISCAL_REJECT_BAD_FIELD);
    device.vendor = 4;
    CHECK_EQ_U64(test, outcome_of(&device), BOOKS_FISCAL_REJECT_BAD_FIELD);
    device = door_journal();
    device.mirror = 3;
    CHECK_EQ_U64(test, outcome_of(&device), BOOKS_FISCAL_REJECT_BAD_FIELD);
    device = door_journal();
    device.reserved[6] = 1;
    CHECK_EQ_U64(test, outcome_of(&device), BOOKS_FISCAL_REJECT_BAD_FIELD);
}

static void t_the_pos_register_goes_with_the_mirror(ctest_t *test) {
    books_fiscal_device_set device = door_journal();
    CHECK(test, open_with_bar_till(false));
    device.pos_register = 4;
    CHECK_EQ_U64(test, outcome_of(&device), BOOKS_FISCAL_REJECT_BAD_FIELD);
    device = made("bar-2", "XB000102", BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS);
    device.pos_register = 0;
    CHECK_EQ_U64(test, outcome_of(&device), BOOKS_FISCAL_REJECT_BAD_FIELD);
    device = made("other-1", "XO000301", BOOKS_REGISTER_OTHER, BOOKS_MIRROR_POS);
    CHECK_EQ_U64(test, outcome_of(&device), BOOKS_FISCAL_REJECT_BAD_FIELD);
    device = made("other-1", "XO000301", BOOKS_REGISTER_OTHER, BOOKS_MIRROR_NONE);
    CHECK_EQ_U64(test, outcome_of(&device), BENCH_ACCEPTED);
}

static void t_serial_and_memory_take_upper_case_letters_and_digits(ctest_t *test) {
    books_fiscal_device_set device = door_journal();
    CHECK(test, open_with_bar_till(true));
    device.serial[2] = 'd';
    CHECK_EQ_U64(test, outcome_of(&device), BOOKS_FISCAL_REJECT_BAD_FIELD);
    device = door_journal();
    device.serial[12] = 'Q';
    CHECK_EQ_U64(test, outcome_of(&device), BOOKS_FISCAL_REJECT_BAD_FIELD);
    device = door_journal();
    device.serial_len = 0;
    CHECK_EQ_U64(test, outcome_of(&device), BOOKS_FISCAL_REJECT_BAD_FIELD);
    device.serial_len = 17;
    CHECK_EQ_U64(test, outcome_of(&device), BOOKS_FISCAL_REJECT_BAD_FIELD);
    device = door_journal();
    device.memory[0] = '-';
    CHECK_EQ_U64(test, outcome_of(&device), BOOKS_FISCAL_REJECT_BAD_FIELD);
    device = door_journal();
    fiscal_bench_text(device.memory, sizeof device.memory, &device.memory_len, "");
    CHECK_EQ_U64(test, outcome_of(&device), BENCH_ACCEPTED);
}

static void t_labels_are_lower_case_starting_with_a_letter(ctest_t *test) {
    books_fiscal_device_set device = door_journal();
    CHECK(test, open_with_bar_till(false));
    fiscal_bench_text(device.label, sizeof device.label, &device.label_len, "1door");
    CHECK_EQ_U64(test, outcome_of(&device), BOOKS_FISCAL_REJECT_BAD_FIELD);
    fiscal_bench_text(device.label, sizeof device.label, &device.label_len, "Door");
    CHECK_EQ_U64(test, outcome_of(&device), BOOKS_FISCAL_REJECT_BAD_FIELD);
    fiscal_bench_text(device.label, sizeof device.label, &device.label_len, "door 1");
    CHECK_EQ_U64(test, outcome_of(&device), BOOKS_FISCAL_REJECT_BAD_FIELD);
    device.label_len = 0;
    CHECK_EQ_U64(test, outcome_of(&device), BOOKS_FISCAL_REJECT_BAD_FIELD);
    fiscal_bench_text(device.label, sizeof device.label, &device.label_len, "door-journal-16c");
    CHECK_EQ_U64(test, outcome_of(&device), BENCH_ACCEPTED);
}

static void t_days_outside_the_range_are_bad_dates(ctest_t *test) {
    books_fiscal_device_set device = door_journal();
    CHECK(test, open_with_bar_till(true));
    device.from_day = BOOKS_DAY_MIN - 1;
    CHECK_EQ_U64(test, outcome_of(&device), BOOKS_FISCAL_REJECT_BAD_DATE);
    device.from_day = BOOKS_DAY_MAX + 1;
    CHECK_EQ_U64(test, outcome_of(&device), BOOKS_FISCAL_REJECT_BAD_DATE);
    device = door_journal();
    device.to_day = device.from_day - 1;
    CHECK_EQ_U64(test, outcome_of(&device), BOOKS_FISCAL_REJECT_BAD_DATE);
    device.to_day = device.from_day;
    CHECK_EQ_U64(test, outcome_of(&device), BENCH_ACCEPTED);
}

static void t_an_id_not_held_is_unknown(ctest_t *test) {
    books_fiscal_device_set device = door_journal();
    CHECK(test, open_with_bar_till(true));
    device.device = 2;
    CHECK_EQ_U64(test, outcome_of(&device), BOOKS_FISCAL_REJECT_UNKNOWN);
    device.device = 200;
    CHECK_EQ_U64(test, outcome_of(&device), BOOKS_FISCAL_REJECT_UNKNOWN);
}

static void t_serial_memory_vendor_mirror_and_register_are_fixed(ctest_t *test) {
    books_fiscal_device_set device = bar_till();
    CHECK(test, open_with_bar_till(false));
    device.device = 1;
    device.serial[7] = '9';
    CHECK_EQ_U64(test, outcome_of(&device), BOOKS_FISCAL_REJECT_FIXED);
    device = bar_till();
    device.device = 1;
    device.memory[7] = '9';
    CHECK_EQ_U64(test, outcome_of(&device), BOOKS_FISCAL_REJECT_FIXED);
    device.memory[7] = '1';
    device.vendor = BOOKS_VENDOR_OTHER;
    CHECK_EQ_U64(test, outcome_of(&device), BOOKS_FISCAL_REJECT_FIXED);
    device.vendor = BOOKS_VENDOR_DAISY;
    device.register_kind = BOOKS_REGISTER_DOOR;
    CHECK_EQ_U64(test, outcome_of(&device), BOOKS_FISCAL_REJECT_FIXED);
    device.register_kind = BOOKS_REGISTER_BAR;
    device.mirror = BOOKS_MIRROR_NONE;
    device.pos_register = 0;
    CHECK_EQ_U64(test, outcome_of(&device), BOOKS_FISCAL_REJECT_FIXED);
}

static void t_label_days_and_pos_register_can_change(ctest_t *test) {
    books_fiscal_device_set device = bar_till();
    CHECK(test, open_with_bar_till(false));
    device.device = 1;
    CHECK_EQ_U64(test, outcome_of(&device), BENCH_NOTHING);
    fiscal_bench_text(device.label, sizeof device.label, &device.label_len, "bar-main");
    device.pos_register = 5;
    device.to_day = fiscal_bench_day("2026-12-31");
    CHECK_EQ_U64(test, outcome_of(&device), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, fiscal_bench_book()->n_devices, 1);
    CHECK_EQ_U64(test, fiscal_device(fiscal_bench_book(), 1)->pos_register, 5);
    CHECK_EQ_I64(test, fiscal_device(fiscal_bench_book(), 1)->to_day, fiscal_bench_day("2026-12-31"));
    CHECK_EQ_U64(test, outcome_of(&device), BENCH_NOTHING);
}

static void t_a_serial_in_use_on_overlapping_days_is_refused(ctest_t *test) {
    books_fiscal_device_set again = bar_till();
    CHECK(test, open_with_bar_till(false));
    fiscal_bench_text(again.label, sizeof again.label, &again.label_len, "bar-again");
    again.from_day = november();
    CHECK_EQ_U64(test, outcome_of(&again), BOOKS_FISCAL_REJECT_BAD_FIELD);
    again.register_kind = BOOKS_REGISTER_DOOR;
    CHECK_EQ_U64(test, outcome_of(&again), BOOKS_FISCAL_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, fiscal_bench_book()->n_devices, 1);
}

static void t_a_device_moved_to_another_register_has_two_records(ctest_t *test) {
    books_fiscal_device_set old_record = bar_till();
    books_fiscal_device_set moved = bar_till();
    int32_t october = bench_month("2026-10");
    CHECK(test, open_with_bar_till(false));
    old_record.device = 1;
    old_record.to_day = november() - 1;
    CHECK_EQ_U64(test, outcome_of(&old_record), BENCH_ACCEPTED);
    fiscal_bench_text(moved.label, sizeof moved.label, &moved.label_len, "door-2");
    moved.register_kind = BOOKS_REGISTER_DOOR;
    moved.from_day = november();
    CHECK_EQ_U64(test, outcome_of(&moved), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, serial_device("XB000101", november() - 1), 1);
    CHECK_EQ_U64(test, serial_device("XB000101", november()), 2);
    CHECK_EQ_U64(test, serial_device("XB00010", november()), 0);
    CHECK(test, fiscal_active(fiscal_bench_book(), 1, october));
    CHECK(test, !fiscal_active(fiscal_bench_book(), 1, november()));
    CHECK(test, !fiscal_active(fiscal_bench_book(), 2, october));
    CHECK(test, fiscal_active(fiscal_bench_book(), 2, november()));
}

static void t_devices_replaced_mid_month_are_both_in_use(ctest_t *test) {
    books_fiscal_device_set retired = bar_till();
    books_fiscal_device_set added = made("bar-2", "XB000102", BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS);
    CHECK(test, open_with_bar_till(false));
    added.from_day = november() + 16;
    retired.device = 1;
    retired.to_day = november() + 8;
    CHECK_EQ_U64(test, outcome_of(&retired), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, outcome_of(&added), BENCH_ACCEPTED);
    CHECK(test, fiscal_active(fiscal_bench_book(), 1, november()));
    CHECK(test, fiscal_active(fiscal_bench_book(), 2, november()));
    CHECK(test, !fiscal_active(fiscal_bench_book(), 1, bench_month("2026-12")));
    CHECK(test, !fiscal_active(fiscal_bench_book(), 2, bench_month("2026-10")));
    CHECK_EQ_U64(test, serial_device("XB000101", november() + 8), 1);
    CHECK_EQ_U64(test, serial_device("XB000101", november() + 9), 0);
    CHECK_EQ_U64(test, serial_device("XB000102", november() + 15), 0);
    CHECK_EQ_U64(test, serial_device("XB000102", november() + 16), 2);
}

static void t_a_ninth_device_finds_the_list_full(ctest_t *test) {
    char serial[] = "XQ00000A";
    books_fiscal_device_set ninth;
    books_fiscal_device_set first = bar_till();
    CHECK(test, open_with_bar_till(false));
    for (unsigned added = 1; added < FISCAL_DEVICES_CAP; added++) {
        books_fiscal_device_set device = made("spare", serial, BOOKS_REGISTER_OTHER, BOOKS_MIRROR_NONE);
        serial[7] = (char)('A' + added);
        CHECK_EQ_U64(test, outcome_of(&device), BENCH_ACCEPTED);
    }
    ninth = made("spare", serial, BOOKS_REGISTER_OTHER, BOOKS_MIRROR_NONE);
    CHECK_EQ_U64(test, outcome_of(&ninth), BOOKS_FISCAL_REJECT_FULL);
    first.device = 1;
    first.to_day = november();
    CHECK_EQ_U64(test, outcome_of(&first), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, fiscal_bench_book()->n_devices, FISCAL_DEVICES_CAP);
}

static void t_a_refusal_names_the_command_device_and_reason(ctest_t *test) {
    books_fiscal_device_set device = bar_till();
    books_fiscal_rejected rejected;
    CHECK(test, open_with_bar_till(false));
    device.device = 1;
    device.vendor = BOOKS_VENDOR_DATECS;
    CHECK_EQ_U64(test, outcome_of(&device), BOOKS_FISCAL_REJECT_FIXED);
    rejected = fiscal_bench_rejected();
    CHECK_EQ_U64(test, rejected.request, BOOKS_REQUEST_MONTHEND_SET_DEVICE);
    CHECK_EQ_U64(test, rejected.device, 1);
    CHECK_EQ_U64(test, rejected.reason, BOOKS_FISCAL_REJECT_FIXED);
    CHECK_EQ_U64(test, rejected.kind, 0);
    CHECK_EQ_I64(test, rejected.month_day, 0);
    CHECK_EQ_U64(test, fiscal_bench_book()->n_rejected, 1);
}

static bool two_doors_added(void) {
    books_fiscal_device_set door = door_journal();
    books_fiscal_device_set second_door = made("door-2", "XD000202", BOOKS_REGISTER_DOOR, BOOKS_MIRROR_NONE);
    return bench_add_device(&door) && bench_add_device(&second_door);
}

static bool two_bars_added(void) {
    books_fiscal_device_set second_bar = made("bar-2", "XB000102", BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS);
    books_fiscal_device_set third_bar = made("bar-3", "XB000103", BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS);
    return bench_add_device(&second_bar) && bench_add_device(&third_bar);
}

static void t_five_devices_of_two_vendors_serve_two_registers(ctest_t *test) {
    const books_fiscal_device_set *found[FISCAL_DEVICES_CAP];
    CHECK(test, open_with_bar_till(false));
    CHECK(test, two_doors_added());
    CHECK(test, two_bars_added());
    CHECK_EQ_U64(test, fiscal_devices(fiscal_bench_book(), found, FISCAL_DEVICES_CAP), 5);
    CHECK_EQ_U64(test, fiscal_devices(fiscal_bench_book(), found, 2), 2);
    CHECK_EQ_U64(test, found[1]->vendor, BOOKS_VENDOR_DATECS);
    CHECK_EQ_U64(test, found[0]->vendor, BOOKS_VENDOR_DAISY);
    CHECK(test, fiscal_device(fiscal_bench_book(), 6) == NULL);
}

CTEST_SUITE("fiscal_device",
    {"new_devices_get_the_next_ids", t_new_devices_get_the_next_ids},
    {"kinds_outside_their_sets_are_bad_fields", t_kinds_outside_their_sets_are_bad_fields},
    {"the_pos_register_goes_with_the_mirror", t_the_pos_register_goes_with_the_mirror},
    {"serial_and_memory_take_upper_case_letters_and_digits", t_serial_and_memory_take_upper_case_letters_and_digits},
    {"labels_are_lower_case_starting_with_a_letter", t_labels_are_lower_case_starting_with_a_letter},
    {"days_outside_the_range_are_bad_dates", t_days_outside_the_range_are_bad_dates},
    {"an_id_not_held_is_unknown", t_an_id_not_held_is_unknown},
    {"serial_memory_vendor_mirror_and_register_are_fixed", t_serial_memory_vendor_mirror_and_register_are_fixed},
    {"label_days_and_pos_register_can_change", t_label_days_and_pos_register_can_change},
    {"a_serial_in_use_on_overlapping_days_is_refused", t_a_serial_in_use_on_overlapping_days_is_refused},
    {"a_device_moved_to_another_register_has_two_records", t_a_device_moved_to_another_register_has_two_records},
    {"devices_replaced_mid_month_are_both_in_use", t_devices_replaced_mid_month_are_both_in_use},
    {"a_ninth_device_finds_the_list_full", t_a_ninth_device_finds_the_list_full},
    {"a_refusal_names_the_command_device_and_reason", t_a_refusal_names_the_command_device_and_reason},
    {"five_devices_of_two_vendors_serve_two_registers", t_five_devices_of_two_vendors_serve_two_registers})
