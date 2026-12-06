#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/ask_close/src/ask_close_glue.h"

typedef struct ask_close_code_held {
    char bytes[BOOKS_SERIAL_MAX];
    uint8_t length;
    uint8_t reserved[7];
} ask_close_code_held;

static void ask_close_refused(const ask_close_run *run, books_answered *answered, core_str_t shown) {
    answered->outcome = BOOKS_OUTCOME_REFUSED;
    ask_close_answer(run, answered, shown);
}

static bool ask_close_required(const ask_close_run *run, bool given, const char *text) {
    if (!given) args_fail(run->reader, text);
    return given;
}

static bool ask_close_addition_named(const ask_close_run *run, const ask_close_device_wanted *wanted) {
    const books_monthend_set_device *request = &wanted->request;
    return ask_close_required(run, (request->given & BOOKS_DEVICE_GIVEN_LABEL) != 0u, "label: required.") &&
           ask_close_required(run, request->vendor != 0u, "vendor: required.") &&
           ask_close_required(run, request->register_kind != 0u, "register: required.") &&
           ask_close_required(run, request->mirror != 0u, "mirror: required.") &&
           ask_close_required(run, wanted->serial_given != 0u, "serial: required.") &&
           ask_close_required(run, (request->given & BOOKS_DEVICE_GIVEN_FROM) != 0u, "from_date: required.");
}

static void ask_close_addition(const ask_close_run *run, const ask_close_device_wanted *wanted) {
    const books_monthend_set_device *request = &wanted->request;
    bool has_pos = (request->given & BOOKS_DEVICE_GIVEN_POS_REGISTER) != 0u;
    if (!ask_close_addition_named(run, wanted)) return;
    if (request->mirror == BOOKS_MIRROR_POS && !has_pos) args_fail(run->reader, "pos_register: required with mirror pos.");
    if (request->mirror == BOOKS_MIRROR_NONE && has_pos) args_fail(run->reader, "pos_register: not with mirror none.");
    if (request->mirror == BOOKS_MIRROR_POS && request->register_kind == BOOKS_REGISTER_OTHER) {
        args_fail(run->reader, "mirror: pos only for register door or bar.");
    }
}

static ask_close_code_held ask_close_held_code(const char *bytes, uint8_t length) {
    ask_close_code_held code;
    memset(&code, 0, sizeof code);
    code.length = ask_close_held_length(length, BOOKS_SERIAL_MAX);
    memcpy(code.bytes, bytes, code.length);
    return code;
}

static bool ask_close_code_differs(bool given, const char *bytes, uint8_t length, const ask_close_code_held *held) {
    return given && (length != held->length || memcmp(bytes, held->bytes, length) != 0);
}

static bool ask_close_fixed_changed(const ask_close_device_wanted *wanted, const books_fiscal_device_set *held) {
    const books_monthend_set_device *request = &wanted->request;
    ask_close_code_held serial = ask_close_held_code(held->serial, held->serial_len);
    ask_close_code_held memory = ask_close_held_code(held->memory, held->memory_len);
    if (request->vendor != 0u && request->vendor != held->vendor) return true;
    if (request->register_kind != 0u && request->register_kind != held->register_kind) return true;
    if (request->mirror != 0u && request->mirror != held->mirror) return true;
    return ask_close_code_differs(wanted->serial_given != 0u, request->serial, request->serial_len, &serial) ||
           ask_close_code_differs(wanted->memory_given != 0u, request->memory, request->memory_len, &memory);
}

static bool ask_close_change(const ask_close_run *run, const ask_close_device_wanted *wanted) {
    const books_monthend_set_device *request = &wanted->request;
    const books_fiscal_device_set *held = fiscal_device(run->reads->fiscal, request->device);
    books_answered answered;
    if (held == NULL || request->given == 0u) {
        args_fail(run->reader, "device: give label, pos_register, from_date or to_date to change.");
        return true;
    }
    if (ask_close_fixed_changed(wanted, held)) {
        memset(&answered, 0, sizeof answered);
        answered.reason = BOOKS_FISCAL_REJECT_FIXED;
        answered.device = request->device;
        ask_close_refused(run, &answered, (core_str_t){NULL, 0});
        return false;
    }
    if ((request->given & BOOKS_DEVICE_GIVEN_POS_REGISTER) != 0u && held->mirror != BOOKS_MIRROR_POS) {
        args_fail(run->reader, "pos_register: not with mirror none.");
    }
    return true;
}

bool ask_close_device_complete(const ask_close_run *run, const ask_close_device_wanted *wanted) {
    if (args_failing(run->reader)) return true;
    if (wanted->request.device != 0u) return ask_close_change(run, wanted);
    ask_close_addition(run, wanted);
    return true;
}

static void ask_close_merge(const ask_close_run *run, const ask_close_device_wanted *wanted,
                            books_fiscal_device_set *record) {
    const books_monthend_set_device *request = &wanted->request;
    const books_fiscal_device_set *held = fiscal_device(run->reads->fiscal, request->device);
    ask_close_code_held serial = ask_close_held_code(request->serial, request->serial_len);
    ask_close_code_held label = ask_close_held_code(request->label, request->label_len);
    memset(record, 0, sizeof *record);
    if (request->device != 0u && held != NULL) *record = *held;
    record->label_len = ask_close_held_length(record->label_len, BOOKS_DEVICE_LABEL_MAX);
    record->serial_len = ask_close_held_length(record->serial_len, BOOKS_SERIAL_MAX);
    if ((request->given & BOOKS_DEVICE_GIVEN_LABEL) != 0u) {
        memcpy(record->label, label.bytes, sizeof record->label);
        record->label_len = label.length;
    }
    if (wanted->serial_given != 0u) {
        memcpy(record->serial, serial.bytes, sizeof record->serial);
        record->serial_len = serial.length;
    }
    if ((request->given & BOOKS_DEVICE_GIVEN_FROM) != 0u) record->from_day = request->from_day;
    if ((request->given & BOOKS_DEVICE_GIVEN_TO) != 0u) record->to_day = request->to_day;
}

static bool ask_close_same(const char *left, uint8_t left_length, const char *right, uint8_t right_length) {
    uint8_t length = ask_close_held_length(right_length, BOOKS_SERIAL_MAX);
    return left_length == length && memcmp(left, right, length) == 0;
}

static int32_t ask_close_last_day(const books_fiscal_device_set *device) {
    return device->to_day == 0 ? BOOKS_DAY_MAX : device->to_day;
}

static bool ask_close_overlap(const books_fiscal_device_set *left, const books_fiscal_device_set *right) {
    return left->from_day <= ask_close_last_day(right) && right->from_day <= ask_close_last_day(left);
}

static uint8_t ask_close_clash(const ask_close_run *run, const books_fiscal_device_set *record, bool by_label) {
    const books_fiscal_device_set *other = NULL;
    for (uint8_t device = 1; (other = fiscal_device(run->reads->fiscal, device)) != NULL; device++) {
        if (device == record->device) continue;
        if (by_label && ask_close_same(record->label, record->label_len, other->label, other->label_len)) return device;
        if (!by_label && ask_close_same(record->serial, record->serial_len, other->serial, other->serial_len) &&
            ask_close_overlap(record, other)) {
            return device;
        }
    }
    return 0;
}

static bool ask_close_taken(const ask_close_run *run, const books_fiscal_device_set *record, uint8_t other,
                            uint8_t refusal) {
    books_answered answered;
    bool by_label = refusal == ASK_CLOSE_REFUSAL_LABEL_TAKEN;
    core_str_t shown = {by_label ? record->label : record->serial, by_label ? record->label_len : record->serial_len};
    memset(&answered, 0, sizeof answered);
    answered.refusal = refusal;
    answered.subject = other;
    answered.device = record->device;
    answered.added = record->device == 0u ? 1u : 0u;
    ask_close_refused(run, &answered, shown);
    return false;
}

bool ask_close_device_free(const ask_close_run *run, const ask_close_device_wanted *wanted) {
    books_fiscal_device_set record;
    uint8_t other = 0;
    ask_close_merge(run, wanted, &record);
    record.device = wanted->request.device;
    other = ask_close_clash(run, &record, true);
    if (other != 0u) return ask_close_taken(run, &record, other, ASK_CLOSE_REFUSAL_LABEL_TAKEN);
    other = ask_close_clash(run, &record, false);
    if (other != 0u) return ask_close_taken(run, &record, other, ASK_CLOSE_REFUSAL_SERIAL_TAKEN);
    return true;
}
