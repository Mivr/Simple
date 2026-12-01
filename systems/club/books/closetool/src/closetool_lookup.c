#include "systems/club/books/closetool/src/closetool_internal.h"

enum { ID_DIGITS_MAX = 3 };

static bool small_id(core_str_t given, uint32_t *number) {
    uint32_t value = 0;
    size_t position;
    if (given.len == 0 || given.len > ID_DIGITS_MAX) return false;
    for (position = 0; position < given.len; position++) {
        char digit = given.ptr[position];
        if (digit < '0' || digit > '9') return false;
        value = value * 10u + (uint32_t)(digit - '0');
    }
    *number = value;
    return value > 0;
}

uint8_t closetool_account_of(const closetool_run_t *run, core_str_t given) {
    uint32_t number = 0;
    if (run->book == NULL) return 0;
    if (small_id(given, &number)) {
        return number <= BANKBOOK_ACCOUNTS_CAP && bankbook_account(run->book, (uint8_t)number) != NULL ? (uint8_t)number : 0;
    }
    return bankbook_account_by_label(run->book, given);
}

static bool label_is(const fiscal_device_t *record, core_str_t given) {
    core_str_t label;
    label.ptr = record->label;
    label.len = closetool_bounded(record->label, sizeof record->label);
    return core_str_eq(label, given);
}

uint8_t closetool_device_of(const closetool_run_t *run, core_str_t given) {
    const fiscal_device_t *record;
    uint32_t number = 0;
    uint8_t device;
    if (run->fiscal == NULL) return 0;
    if (small_id(given, &number)) {
        return number <= FISCAL_DEVICES_CAP && fiscal_device(run->fiscal, (uint8_t)number) != NULL ? (uint8_t)number : 0;
    }
    for (device = 1; (record = fiscal_device(run->fiscal, device)) != NULL; device++) {
        if (label_is(record, given)) return device;
    }
    return 0;
}

closetool_arg_t closetool_arg_device(const closetool_run_t *run, const json_value_t *args, uint8_t *device,
                                     core_buf_t *text) {
    const json_value_t *given = closetool_arg(args, "device");
    core_str_t name;
    if (given == NULL) return CLOSETOOL_ARG_ABSENT;
    *device = json_get_str(given, &name) ? closetool_device_of(run, name) : 0;
    if (*device != 0) return CLOSETOOL_ARG_GIVEN;
    closetool_put_line(text, "device: give a device label or id from devices.");
    return CLOSETOOL_ARG_BAD;
}

void closetool_put_account_label(core_buf_t *text, const closetool_run_t *run, uint8_t account) {
    const bankbook_account_t *record = run->book == NULL ? NULL : bankbook_account(run->book, account);
    if (record == NULL || record->label_len == 0) {
        closetool_put(text, "account ");
        core_buf_put_u64(text, account);
        return;
    }
    core_buf_put(text, record->label, record->label_len);
}

void closetool_put_device_label(core_buf_t *text, const closetool_run_t *run, uint8_t device) {
    const fiscal_device_t *record = run->fiscal == NULL ? NULL : fiscal_device(run->fiscal, device);
    if (record == NULL || record->label_len == 0) {
        closetool_put(text, "device ");
        core_buf_put_u64(text, device);
        return;
    }
    core_buf_put(text, record->label, record->label_len);
}
