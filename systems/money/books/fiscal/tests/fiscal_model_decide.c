#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/fiscal/tests/fiscal_model.h"

typedef struct model_asked {
    call_request call;
    int32_t month_day;
    uint8_t device;
    uint8_t kind;
    uint8_t source;
    uint8_t added;
    uint16_t request;
} model_asked;

static void put(model_result *result, uint16_t kind, const void *payload, uint32_t length) {
    result->kinds[result->count] = kind;
    result->lengths[result->count] = length;
    memset(result->bytes[result->count], 0, MODEL_BYTES);
    memcpy(result->bytes[result->count], payload, length);
    result->count++;
}

static void answer(model_result *result, const model_asked *asked, uint8_t outcome, uint8_t reason) {
    books_answered answered;
    memset(&answered, 0, sizeof answered);
    answered.call = asked->call;
    answered.outcome = outcome;
    answered.reason = reason;
    answered.added = asked->added;
    answered.device = asked->device <= BOOKS_DEVICES_MAX ? asked->device : 0;
    answered.report = asked->kind <= BOOKS_REPORT_VAT ? asked->kind : 0;
    answered.report_source = asked->source <= BOOKS_REPORT_ZSUM ? asked->source : 0;
    answered.month_day = asked->month_day >= 0 && asked->month_day <= BOOKS_DAY_MAX ? asked->month_day : 0;
    put(result, BOOKS_ANSWERED_DEVICES, &answered, sizeof answered);
}

static void refuse(model_result *result, const model_asked *asked, uint8_t reason) {
    books_fiscal_rejected rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.month_day = asked->month_day;
    rejected.request = asked->request;
    rejected.device = asked->device;
    rejected.kind = asked->kind;
    rejected.source = asked->source;
    rejected.reason = reason;
    put(result, BOOKS_FISCAL_REJECTED, &rejected, sizeof rejected);
    answer(result, asked, BOOKS_OUTCOME_REFUSED, reason);
}

static books_fiscal_device_set device_sent(const books_monthend_set_device *request) {
    books_fiscal_device_set device;
    memset(&device, 0, sizeof device);
    memcpy(&device, (const unsigned char *)request + sizeof request->call, offsetof(books_fiscal_device_set, mirror));
    device.mirror = request->mirror;
    return device;
}

static void merge_fixed(books_fiscal_device_set *device, const books_monthend_set_device *request) {
    device->vendor = request->vendor == 0 ? device->vendor : request->vendor;
    device->register_kind = request->register_kind == 0 ? device->register_kind : request->register_kind;
    device->mirror = request->mirror == 0 ? device->mirror : request->mirror;
    if (request->serial_len > 0) {
        device->serial_len = request->serial_len;
        memcpy(device->serial, request->serial, sizeof device->serial);
    }
    if (request->memory_len > 0) {
        device->memory_len = request->memory_len;
        memcpy(device->memory, request->memory, sizeof device->memory);
    }
}

static void merge_given(books_fiscal_device_set *device, const books_monthend_set_device *request) {
    if (request->given & BOOKS_DEVICE_GIVEN_LABEL) {
        device->label_len = request->label_len;
        memcpy(device->label, request->label, sizeof device->label);
    }
    if (request->given & BOOKS_DEVICE_GIVEN_POS_REGISTER) device->pos_register = request->pos_register;
    if (request->given & BOOKS_DEVICE_GIVEN_FROM) device->from_day = request->from_day;
    if (request->given & BOOKS_DEVICE_GIVEN_TO) device->to_day = request->to_day;
}

static bool fixed_same(const books_fiscal_device_set *left, const books_fiscal_device_set *right) {
    if (left->vendor != right->vendor || left->mirror != right->mirror) return false;
    if (left->register_kind != right->register_kind || left->serial_len != right->serial_len) return false;
    if (left->memory_len != right->memory_len || memcmp(left->memory, right->memory, sizeof left->memory) != 0) {
        return false;
    }
    return memcmp(left->serial, right->serial, sizeof left->serial) == 0;
}

static int32_t until(const books_fiscal_device_set *device) {
    return device->to_day == 0 ? BOOKS_DAY_MAX : device->to_day;
}

static bool serial_taken(const fiscal_book *book, const books_fiscal_device_set *device) {
    for (uint32_t number = 1; number <= model_devices_used(book); number++) {
        const books_fiscal_device_set *other = fiscal_model_device(book, number);
        bool same = other->serial_len == device->serial_len &&
                    memcmp(other->serial, device->serial, sizeof other->serial) == 0;
        if (number == device->device || !same) continue;
        if (other->from_day <= until(device) && device->from_day <= until(other)) return true;
    }
    return false;
}

static uint8_t request_fault(const books_monthend_set_device *request, const books_fiscal_device_set *device) {
    if (!fiscal_model_zero(request->reserved, sizeof request->reserved)) return BOOKS_FISCAL_REJECT_BAD_FIELD;
    if (request->given > BOOKS_DEVICE_GIVEN_ALL) return BOOKS_FISCAL_REJECT_BAD_FIELD;
    return model_device_fault(device);
}

static uint8_t device_reason(const fiscal_book *book, const books_monthend_set_device *request,
                             const books_fiscal_device_set *held, const books_fiscal_device_set *device) {
    uint8_t fault = request_fault(request, device);
    if (fault != MODEL_FINE) return fault;
    if (request->device != 0 && held == NULL) return BOOKS_FISCAL_REJECT_UNKNOWN;
    if (held != NULL && !fixed_same(held, device)) return BOOKS_FISCAL_REJECT_FIXED;
    if (serial_taken(book, device)) return BOOKS_FISCAL_REJECT_BAD_FIELD;
    if (held == NULL && model_devices_used(book) == FISCAL_DEVICES_CAP) return BOOKS_FISCAL_REJECT_FULL;
    return MODEL_FINE;
}

static void decide_device(const fiscal_book *book, const books_monthend_set_device *request, model_result *result) {
    model_asked asked = {.call = request->call, .device = request->device, .added = request->device == 0,
                         .request = BOOKS_REQUEST_MONTHEND_SET_DEVICE};
    const books_fiscal_device_set *held = request->device == 0 ? NULL : fiscal_model_device(book, request->device);
    books_fiscal_device_set device = held == NULL ? device_sent(request) : *held;
    uint8_t reason;
    if (held != NULL) {
        merge_fixed(&device, request);
        merge_given(&device, request);
    }
    reason = device_reason(book, request, held, &device);
    if (reason != MODEL_FINE) {
        refuse(result, &asked, reason);
    } else if (held != NULL && memcmp(held, &device, sizeof device) == 0) {
        answer(result, &asked, BOOKS_OUTCOME_UNCHANGED, 0);
    } else {
        device.device = held == NULL ? (uint8_t)(model_devices_used(book) + 1u) : device.device;
        asked.device = device.device;
        put(result, BOOKS_FISCAL_DEVICE_SET, &device, sizeof device);
        answer(result, &asked, BOOKS_OUTCOME_DONE, 0);
    }
}

static books_fiscal_report_set report_sent(const books_monthend_submit_fiscal_report *request) {
    books_fiscal_report_set report;
    memcpy(&report, (const unsigned char *)request + sizeof request->call, sizeof report);
    return report;
}

static uint8_t report_reason(const fiscal_book *book, const books_monthend_submit_fiscal_report *request,
                             const books_fiscal_report_set *report) {
    const books_fiscal_device_set *device = fiscal_model_device(book, report->device);
    uint8_t fault = model_report_fault(report);
    if (!fiscal_model_zero(request->reserved, sizeof request->reserved)) return BOOKS_FISCAL_REJECT_BAD_FIELD;
    if (fault != MODEL_FINE) return fault;
    if (device == NULL) return BOOKS_FISCAL_REJECT_UNKNOWN;
    if (report->source == BOOKS_REPORT_ZSUM && device->mirror == BOOKS_MIRROR_POS) {
        return BOOKS_FISCAL_REJECT_BAD_FIELD;
    }
    fault = model_report_range_fault(report);
    if (fault != MODEL_FINE) return fault;
    if (!fiscal_model_active(device, report->month_day)) return BOOKS_FISCAL_REJECT_NOT_ACTIVE;
    return fiscal_model_closed(book, report->month_day) ? BOOKS_FISCAL_REJECT_CLOSED : MODEL_FINE;
}

static uint8_t held_reason(const fiscal_book *book, const books_fiscal_report_set *held,
                           const books_fiscal_report_set *report) {
    if (held == NULL) return model_reports_used(book) == FISCAL_REPORTS_CAP ? BOOKS_FISCAL_REJECT_FULL : MODEL_FINE;
    if ((held->flags & BOOKS_REPORT_CHECKED) == 0 || (report->flags & BOOKS_REPORT_CHECKED) != 0) return MODEL_FINE;
    return BOOKS_FISCAL_REJECT_PERSON_DECIDED;
}

static void decide_report(const fiscal_book *book, const books_monthend_submit_fiscal_report *request,
                          model_result *result) {
    books_fiscal_report_set report = report_sent(request);
    model_asked asked = {.call = request->call, .month_day = request->month_day, .device = request->device,
                         .kind = request->kind, .source = request->source,
                         .request = BOOKS_REQUEST_MONTHEND_SUBMIT_FISCAL_REPORT};
    uint8_t reason = report_reason(book, request, &report);
    const books_fiscal_report_set *held = reason == MODEL_FINE ? fiscal_model_held(book, &report) : NULL;
    bool same = held != NULL && memcmp(held, &report, sizeof report) == 0;
    if (reason == MODEL_FINE) reason = held_reason(book, held, &report);
    if (same) {
        answer(result, &asked, BOOKS_OUTCOME_UNCHANGED, 0);
    } else if (reason != MODEL_FINE) {
        refuse(result, &asked, reason);
    } else {
        put(result, BOOKS_FISCAL_REPORT_SET, &report, sizeof report);
        answer(result, &asked, BOOKS_OUTCOME_DONE, 0);
    }
}

void fiscal_model_decide(const fiscal_book *book, uint16_t kind, const unsigned char *bytes, model_result *result) {
    books_monthend_set_device device;
    books_monthend_submit_fiscal_report report;
    memset(result, 0, sizeof *result);
    if (kind == BOOKS_MONTHEND_SET_DEVICE) {
        memcpy(&device, bytes, sizeof device);
        if (model_call_fine(&device.call)) decide_device(book, &device, result);
        return;
    }
    memcpy(&report, bytes, sizeof report);
    if (model_call_fine(&report.call)) decide_report(book, &report, result);
}
