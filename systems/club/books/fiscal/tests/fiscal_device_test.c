#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/fiscal/tests/fifx.h"

static fifx_books_t g_books;

static int32_t november(void) {
    return fifx_month("2026-11");
}

static fiscal_device_t bar_till(void) {
    return fifx_device("bar-1", "XB000101", SALES_REG_BAR, FISCAL_MIRROR_POS, fifx_month("2026-06"));
}

static fiscal_device_t door_journal(void) {
    return fifx_device("door-1", "XD000201", SALES_REG_DOOR, FISCAL_MIRROR_NONE, fifx_month("2026-02"));
}

static void reset_with_bar_till(void) {
    fiscal_device_t till = bar_till();
    memset(&g_books, 0, sizeof g_books);
    (void)fifx_add_device(&g_books, &till);
}

static uint8_t serial_device(const char *serial, int32_t day) {
    const fiscal_device_t *found = fiscal_device_by_serial(&g_books.fiscal, core_str_from_cstr(serial), day);
    return found == NULL ? 0 : found->device;
}

static uint8_t outcome_of(const fiscal_device_t *device) {
    return fifx_device_outcome(&g_books, device);
}

static void t_new_devices_get_the_next_ids(ctest_t *test) {
    fiscal_device_t door = door_journal();
    reset_with_bar_till();
    CHECK_EQ_U64(test, outcome_of(&door), FIFX_ACCEPTED);
    CHECK_EQ_U64(test, g_books.fiscal.n_devices, 2);
    CHECK_EQ_U64(test, fiscal_device(&g_books.fiscal, 1)->device, 1);
    CHECK_EQ_U64(test, fiscal_device(&g_books.fiscal, 2)->device, 2);
    CHECK_EQ_U64(test, fiscal_device(&g_books.fiscal, 2)->mirror, FISCAL_MIRROR_NONE);
    CHECK_EQ_U64(test, fiscal_device(&g_books.fiscal, 1)->pos_register, FIFX_POS_REGISTER);
}

static void t_kinds_outside_their_sets_are_bad_fields(ctest_t *test) {
    fiscal_device_t device = door_journal();
    reset_with_bar_till();
    device.register_kind = 4;
    CHECK_EQ_U64(test, outcome_of(&device), FISCAL_REJECT_BAD_FIELD);
    device = door_journal();
    device.vendor = 0;
    CHECK_EQ_U64(test, outcome_of(&device), FISCAL_REJECT_BAD_FIELD);
    device.vendor = 4;
    CHECK_EQ_U64(test, outcome_of(&device), FISCAL_REJECT_BAD_FIELD);
    device = door_journal();
    device.mirror = 3;
    CHECK_EQ_U64(test, outcome_of(&device), FISCAL_REJECT_BAD_FIELD);
    device = door_journal();
    device.reserved[6] = 1;
    CHECK_EQ_U64(test, outcome_of(&device), FISCAL_REJECT_BAD_FIELD);
}

static void t_the_pos_register_goes_with_the_mirror(ctest_t *test) {
    fiscal_device_t device = door_journal();
    reset_with_bar_till();
    device.pos_register = 4;
    CHECK_EQ_U64(test, outcome_of(&device), FISCAL_REJECT_BAD_FIELD);
    device = fifx_device("bar-2", "XB000102", SALES_REG_BAR, FISCAL_MIRROR_POS, november());
    device.pos_register = 0;
    CHECK_EQ_U64(test, outcome_of(&device), FISCAL_REJECT_BAD_FIELD);
    device = fifx_device("other-1", "XO000301", SALES_REG_OTHER, FISCAL_MIRROR_POS, november());
    CHECK_EQ_U64(test, outcome_of(&device), FISCAL_REJECT_BAD_FIELD);
    device = fifx_device("other-1", "XO000301", SALES_REG_OTHER, FISCAL_MIRROR_NONE, november());
    CHECK_EQ_U64(test, outcome_of(&device), FIFX_ACCEPTED);
}

static void t_serial_and_memory_take_upper_case_letters_and_digits(ctest_t *test) {
    fiscal_device_t device = door_journal();
    reset_with_bar_till();
    device.serial[2] = 'd';
    CHECK_EQ_U64(test, outcome_of(&device), FISCAL_REJECT_BAD_FIELD);
    device = door_journal();
    device.serial[12] = 'Q';
    CHECK_EQ_U64(test, outcome_of(&device), FISCAL_REJECT_BAD_FIELD);
    device = door_journal();
    device.serial_len = 0;
    CHECK_EQ_U64(test, outcome_of(&device), FISCAL_REJECT_BAD_FIELD);
    device.serial_len = 17;
    CHECK_EQ_U64(test, outcome_of(&device), FISCAL_REJECT_BAD_FIELD);
    device = door_journal();
    device.memory[0] = '-';
    CHECK_EQ_U64(test, outcome_of(&device), FISCAL_REJECT_BAD_FIELD);
    device = door_journal();
    fifx_text(device.memory, sizeof device.memory, &device.memory_len, "");
    CHECK_EQ_U64(test, outcome_of(&device), FIFX_ACCEPTED);
}

static void t_labels_are_lower_case_starting_with_a_letter(ctest_t *test) {
    fiscal_device_t device = door_journal();
    reset_with_bar_till();
    fifx_text(device.label, sizeof device.label, &device.label_len, "1door");
    CHECK_EQ_U64(test, outcome_of(&device), FISCAL_REJECT_BAD_FIELD);
    fifx_text(device.label, sizeof device.label, &device.label_len, "Door");
    CHECK_EQ_U64(test, outcome_of(&device), FISCAL_REJECT_BAD_FIELD);
    fifx_text(device.label, sizeof device.label, &device.label_len, "door 1");
    CHECK_EQ_U64(test, outcome_of(&device), FISCAL_REJECT_BAD_FIELD);
    device.label_len = 0;
    CHECK_EQ_U64(test, outcome_of(&device), FISCAL_REJECT_BAD_FIELD);
    fifx_text(device.label, sizeof device.label, &device.label_len, "door-journal-16c");
    CHECK_EQ_U64(test, outcome_of(&device), FIFX_ACCEPTED);
}

static void t_days_outside_the_range_are_bad_dates(ctest_t *test) {
    fiscal_device_t device = door_journal();
    reset_with_bar_till();
    device.from_day = FISCAL_DAY_MIN - 1;
    CHECK_EQ_U64(test, outcome_of(&device), FISCAL_REJECT_BAD_DATE);
    device.from_day = FISCAL_DAY_MAX + 1;
    CHECK_EQ_U64(test, outcome_of(&device), FISCAL_REJECT_BAD_DATE);
    device = door_journal();
    device.to_day = device.from_day - 1;
    CHECK_EQ_U64(test, outcome_of(&device), FISCAL_REJECT_BAD_DATE);
    device.to_day = device.from_day;
    CHECK_EQ_U64(test, outcome_of(&device), FIFX_ACCEPTED);
}

static void t_an_id_not_held_is_unknown(ctest_t *test) {
    fiscal_device_t device = door_journal();
    reset_with_bar_till();
    device.device = 2;
    CHECK_EQ_U64(test, outcome_of(&device), FISCAL_REJECT_UNKNOWN);
    device.device = 200;
    CHECK_EQ_U64(test, outcome_of(&device), FISCAL_REJECT_UNKNOWN);
}

static void t_serial_memory_vendor_mirror_and_register_are_fixed(ctest_t *test) {
    fiscal_device_t device = bar_till();
    reset_with_bar_till();
    device.device = 1;
    device.serial[7] = '9';
    CHECK_EQ_U64(test, outcome_of(&device), FISCAL_REJECT_FIXED);
    device = bar_till();
    device.device = 1;
    device.memory[7] = '9';
    CHECK_EQ_U64(test, outcome_of(&device), FISCAL_REJECT_FIXED);
    device.memory[7] = '1';
    device.vendor = FISCAL_VENDOR_OTHER;
    CHECK_EQ_U64(test, outcome_of(&device), FISCAL_REJECT_FIXED);
    device.vendor = FISCAL_VENDOR_DAISY;
    device.register_kind = SALES_REG_DOOR;
    CHECK_EQ_U64(test, outcome_of(&device), FISCAL_REJECT_FIXED);
    device.register_kind = SALES_REG_BAR;
    device.mirror = FISCAL_MIRROR_NONE;
    device.pos_register = 0;
    CHECK_EQ_U64(test, outcome_of(&device), FISCAL_REJECT_FIXED);
}

static void t_label_days_and_pos_register_can_change(ctest_t *test) {
    fiscal_device_t device = bar_till();
    reset_with_bar_till();
    device.device = 1;
    CHECK_EQ_U64(test, outcome_of(&device), FIFX_NOTHING);
    fifx_text(device.label, sizeof device.label, &device.label_len, "bar-main");
    device.pos_register = 5;
    device.to_day = fifx_day("2026-12-31");
    CHECK_EQ_U64(test, outcome_of(&device), FIFX_ACCEPTED);
    CHECK_EQ_U64(test, g_books.fiscal.n_devices, 1);
    CHECK_EQ_U64(test, fiscal_device(&g_books.fiscal, 1)->pos_register, 5);
    CHECK_EQ_I64(test, fiscal_device(&g_books.fiscal, 1)->to_day, fifx_day("2026-12-31"));
    CHECK_EQ_U64(test, outcome_of(&device), FIFX_NOTHING);
}

static void t_a_serial_in_use_on_overlapping_days_is_refused(ctest_t *test) {
    fiscal_device_t again = bar_till();
    reset_with_bar_till();
    fifx_text(again.label, sizeof again.label, &again.label_len, "bar-again");
    again.from_day = november();
    CHECK_EQ_U64(test, outcome_of(&again), FISCAL_REJECT_BAD_FIELD);
    again.register_kind = SALES_REG_DOOR;
    CHECK_EQ_U64(test, outcome_of(&again), FISCAL_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, g_books.fiscal.n_devices, 1);
}

static void t_a_device_moved_to_another_register_has_two_records(ctest_t *test) {
    fiscal_device_t old_record = bar_till();
    fiscal_device_t moved = bar_till();
    int32_t october = fifx_month("2026-10");
    reset_with_bar_till();
    old_record.device = 1;
    old_record.to_day = november() - 1;
    CHECK_EQ_U64(test, outcome_of(&old_record), FIFX_ACCEPTED);
    fifx_text(moved.label, sizeof moved.label, &moved.label_len, "door-2");
    moved.register_kind = SALES_REG_DOOR;
    moved.from_day = november();
    CHECK_EQ_U64(test, outcome_of(&moved), FIFX_ACCEPTED);
    CHECK_EQ_U64(test, serial_device("XB000101", november() - 1), 1);
    CHECK_EQ_U64(test, serial_device("XB000101", november()), 2);
    CHECK_EQ_U64(test, serial_device("XB00010", november()), 0);
    CHECK(test, fiscal_active(&g_books.fiscal, 1, october));
    CHECK(test, !fiscal_active(&g_books.fiscal, 1, november()));
    CHECK(test, !fiscal_active(&g_books.fiscal, 2, october));
    CHECK(test, fiscal_active(&g_books.fiscal, 2, november()));
}

static void t_devices_replaced_mid_month_are_both_in_use(ctest_t *test) {
    fiscal_device_t retired = bar_till();
    fiscal_device_t added = fifx_device("bar-2", "XB000102", SALES_REG_BAR, FISCAL_MIRROR_POS, november() + 16);
    reset_with_bar_till();
    retired.device = 1;
    retired.to_day = november() + 8;
    CHECK_EQ_U64(test, outcome_of(&retired), FIFX_ACCEPTED);
    CHECK_EQ_U64(test, outcome_of(&added), FIFX_ACCEPTED);
    CHECK(test, fiscal_active(&g_books.fiscal, 1, november()));
    CHECK(test, fiscal_active(&g_books.fiscal, 2, november()));
    CHECK(test, !fiscal_active(&g_books.fiscal, 1, fifx_month("2026-12")));
    CHECK(test, !fiscal_active(&g_books.fiscal, 2, fifx_month("2026-10")));
    CHECK_EQ_U64(test, serial_device("XB000101", november() + 8), 1);
    CHECK_EQ_U64(test, serial_device("XB000101", november() + 9), 0);
    CHECK_EQ_U64(test, serial_device("XB000102", november() + 15), 0);
    CHECK_EQ_U64(test, serial_device("XB000102", november() + 16), 2);
}

static void t_a_ninth_device_finds_the_list_full(ctest_t *test) {
    char serial[] = "XQ00000A";
    unsigned added;
    reset_with_bar_till();
    for (added = 1; added < FISCAL_DEVICES_CAP; added++) {
        fiscal_device_t device = fifx_device("spare", serial, SALES_REG_OTHER, FISCAL_MIRROR_NONE, november());
        serial[7] = (char)('A' + added);
        CHECK_EQ_U64(test, outcome_of(&device), FIFX_ACCEPTED);
    }
    {
        fiscal_device_t ninth = fifx_device("spare", serial, SALES_REG_OTHER, FISCAL_MIRROR_NONE, november());
        fiscal_device_t first = bar_till();
        CHECK_EQ_U64(test, outcome_of(&ninth), FISCAL_REJECT_FULL);
        first.device = 1;
        first.to_day = november();
        CHECK_EQ_U64(test, outcome_of(&first), FIFX_ACCEPTED);
    }
    CHECK_EQ_U64(test, g_books.fiscal.n_devices, FISCAL_DEVICES_CAP);
}

static void t_a_refusal_names_the_command_device_and_reason(ctest_t *test) {
    fiscal_device_t device = bar_till();
    ev_t out[FIFX_FACTS_CAP];
    fiscal_rejected_t rejected;
    reset_with_bar_till();
    device.device = 1;
    device.vendor = FISCAL_VENDOR_DATECS;
    CHECK_EQ_U64(test, fifx_run(&g_books, FISCAL_PUT_DEVICE, &device, sizeof device, out), 1);
    rejected = fifx_rejected(&out[0]);
    CHECK_EQ_U64(test, rejected.command, FISCAL_PUT_DEVICE);
    CHECK_EQ_U64(test, rejected.device, 1);
    CHECK_EQ_U64(test, rejected.reason, FISCAL_REJECT_FIXED);
    CHECK_EQ_U64(test, rejected.kind, 0);
    CHECK_EQ_U64(test, g_books.fiscal.n_rejected, 1);
}

static void t_five_devices_of_two_vendors_serve_two_registers(ctest_t *test) {
    const fiscal_device_t *found[FISCAL_DEVICES_CAP];
    fiscal_device_t door = door_journal();
    fiscal_device_t second_door = fifx_device("door-2", "XD000202", SALES_REG_DOOR, FISCAL_MIRROR_NONE, november());
    fiscal_device_t second_bar = fifx_device("bar-2", "XB000102", SALES_REG_BAR, FISCAL_MIRROR_POS, november());
    fiscal_device_t third_bar = fifx_device("bar-3", "XB000103", SALES_REG_BAR, FISCAL_MIRROR_POS, november());
    reset_with_bar_till();
    CHECK(test, fifx_add_device(&g_books, &door) && fifx_add_device(&g_books, &second_door));
    CHECK(test, fifx_add_device(&g_books, &second_bar) && fifx_add_device(&g_books, &third_bar));
    CHECK_EQ_U64(test, fiscal_devices(&g_books.fiscal, found, FISCAL_DEVICES_CAP), 5);
    CHECK_EQ_U64(test, fiscal_devices(&g_books.fiscal, found, 2), 2);
    CHECK_EQ_U64(test, found[1]->vendor, FISCAL_VENDOR_DATECS);
    CHECK_EQ_U64(test, found[0]->vendor, FISCAL_VENDOR_DAISY);
    CHECK(test, fiscal_device(&g_books.fiscal, 6) == NULL);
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
