#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/fiscal/src/fiscal_glue.h"

static void take_code(char *field, uint8_t *length, const char *given, uint8_t given_len) {
    if (given_len == 0) return;
    memcpy(field, given, BOOKS_SERIAL_MAX);
    *length = given_len;
}

static books_fiscal_device_set as_sent(const books_monthend_set_device *event) {
    books_fiscal_device_set record;
    memset(&record, 0, sizeof record);
    record.device = event->device;
    record.register_kind = event->register_kind;
    record.pos_register = event->pos_register;
    record.from_day = event->from_day;
    record.to_day = event->to_day;
    record.vendor = event->vendor;
    record.mirror = event->mirror;
    memcpy(record.serial, event->serial, sizeof record.serial);
    memcpy(record.memory, event->memory, sizeof record.memory);
    memcpy(record.label, event->label, sizeof record.label);
    record.serial_len = event->serial_len;
    record.memory_len = event->memory_len;
    record.label_len = event->label_len;
    return record;
}

static void overlay_fixed(books_fiscal_device_set *record, const books_monthend_set_device *event) {
    if (event->vendor != 0) record->vendor = event->vendor;
    if (event->register_kind != 0) record->register_kind = event->register_kind;
    if (event->mirror != 0) record->mirror = event->mirror;
    take_code(record->serial, &record->serial_len, event->serial, event->serial_len);
    take_code(record->memory, &record->memory_len, event->memory, event->memory_len);
}

static void overlay_given(books_fiscal_device_set *record, const books_monthend_set_device *event) {
    if ((event->given & BOOKS_DEVICE_GIVEN_LABEL) != 0) {
        memcpy(record->label, event->label, sizeof record->label);
        record->label_len = event->label_len;
    }
    if ((event->given & BOOKS_DEVICE_GIVEN_POS_REGISTER) != 0) record->pos_register = event->pos_register;
    if ((event->given & BOOKS_DEVICE_GIVEN_FROM) != 0) record->from_day = event->from_day;
    if ((event->given & BOOKS_DEVICE_GIVEN_TO) != 0) record->to_day = event->to_day;
}

static books_fiscal_device_set wanted_record(const books_fiscal_device_set *held,
                                             const books_monthend_set_device *event) {
    books_fiscal_device_set record;
    if (event->device == 0 || held == NULL) return as_sent(event);
    record = *held;
    record.device = event->device;
    overlay_fixed(&record, event);
    overlay_given(&record, event);
    return record;
}

static bool fixed_equal(const books_fiscal_device_set *held, const books_fiscal_device_set *device) {
    return held->serial_len == device->serial_len && held->memory_len == device->memory_len &&
           memcmp(held->serial, device->serial, sizeof held->serial) == 0 &&
           memcmp(held->memory, device->memory, sizeof held->memory) == 0 && held->vendor == device->vendor &&
           held->mirror == device->mirror && held->register_kind == device->register_kind;
}

static int32_t last_day_of(const books_fiscal_device_set *device) {
    return device->to_day == 0 ? BOOKS_DAY_MAX : device->to_day;
}

static bool serial_overlaps(const fiscal_book *book, const books_fiscal_device_set *device) {
    uint32_t used = fiscal_devices_used(book);
    for (uint32_t position = 0; position < used; position++) {
        const books_fiscal_device_set *other = &book->devices[position];
        if (position + 1u == device->device || other->serial_len != device->serial_len) continue;
        if (memcmp(other->serial, device->serial, sizeof other->serial) != 0) continue;
        if (other->from_day <= last_day_of(device) && device->from_day <= last_day_of(other)) return true;
    }
    return false;
}

static uint8_t request_problem(const books_monthend_set_device *event, const books_fiscal_device_set *record) {
    if (!fiscal_all_zero(event->reserved, sizeof event->reserved)) return BOOKS_FISCAL_REJECT_BAD_FIELD;
    if (event->given > BOOKS_DEVICE_GIVEN_ALL) return BOOKS_FISCAL_REJECT_BAD_FIELD;
    return fiscal_device_problem(record);
}

static uint8_t device_problem(const fiscal_book *book, const books_fiscal_device_set *held,
                              const books_monthend_set_device *event, const books_fiscal_device_set *record) {
    uint8_t problem = request_problem(event, record);
    if (problem != FISCAL_VALID) return problem;
    if (event->device != 0 && held == NULL) return BOOKS_FISCAL_REJECT_UNKNOWN;
    if (held != NULL && !fixed_equal(held, record)) return BOOKS_FISCAL_REJECT_FIXED;
    if (serial_overlaps(book, record)) return BOOKS_FISCAL_REJECT_BAD_FIELD;
    if (held == NULL && fiscal_devices_used(book) >= FISCAL_DEVICES_CAP) return BOOKS_FISCAL_REJECT_FULL;
    return FISCAL_VALID;
}

static void set_device(ev_out *out, const fiscal_book *book, const books_monthend_set_device *event,
                       fiscal_asked *asked) {
    const books_fiscal_device_set *held = event->device == 0 ? NULL : fiscal_device(book, event->device);
    books_fiscal_device_set record = wanted_record(held, event);
    uint8_t problem = device_problem(book, held, event, &record);
    if (problem != FISCAL_VALID) {
        (void)fiscal_refuse(out, asked, BOOKS_REQUEST_MONTHEND_SET_DEVICE, problem);
        return;
    }
    if (held != NULL && memcmp(held, &record, sizeof record) == 0) {
        (void)fiscal_answer(out, asked, BOOKS_OUTCOME_UNCHANGED, 0);
        return;
    }
    if (held == NULL) record.device = (uint8_t)(fiscal_devices_used(book) + 1u);
    asked->device = record.device;
    if (!fiscal_emit_device_set(out, &record)) return;
    (void)fiscal_answer(out, asked, BOOKS_OUTCOME_DONE, 0);
}

void fiscal_on_set_device(const ev_view *view, const ev_head *head, const books_monthend_set_device *event,
                          ev_out *out) {
    const fiscal_book *book = fiscal_read_book(view);
    fiscal_asked asked = {.call = &event->call, .device = event->device, .added = event->device == 0 ? 1u : 0u};
    (void)head;
    if (!fiscal_call_holds(&event->call)) return;
    if (book == NULL) {
        (void)fiscal_answer(out, &asked, BOOKS_OUTCOME_BROKEN, 0);
        return;
    }
    set_device(out, book, event, &asked);
}

static bool device_fact_ok(const fiscal_book *book, const books_fiscal_device_set *device) {
    uint32_t used = fiscal_devices_used(book);
    if (fiscal_device_problem(device) != FISCAL_VALID) return false;
    return device->device >= 1 && device->device <= used + 1u && device->device <= FISCAL_DEVICES_CAP;
}

void fiscal_book_on_device_set(fiscal_book *book, const ev_head *head, const books_fiscal_device_set *event) {
    (void)head;
    if (!device_fact_ok(book, event)) {
        fiscal_count_rejected(book);
        return;
    }
    book->devices[event->device - 1u] = *event;
    if (event->device > fiscal_devices_used(book)) book->n_devices = event->device;
}
