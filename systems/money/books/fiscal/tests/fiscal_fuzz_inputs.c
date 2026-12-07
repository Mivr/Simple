#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/fiscal/tests/fiscal_fuzz.h"

enum { STORED_KINDS = 10, CALL_SPOILS = 96 };

void fiscal_fuzz_prelude(fiscal_book *book, uint8_t selector) {
    switch (selector % FUZZ_PRELUDES) {
    case 1: book->n_rejected = UINT32_MAX - 1u; break;
    case 2: book->n_devices = UINT32_MAX; break;
    case 3: book->n_reports = UINT32_MAX; break;
    default: break;
    }
}

static void put_record(fuzz_record *record, uint16_t kind, const void *payload, uint32_t length) {
    record->kind = kind;
    record->length = length;
    memcpy(record->bytes, payload, length);
}

static void stored_device(fuzz_draw *draw, fuzz_record *record) {
    books_fiscal_device_set device;
    memset(&device, 0, sizeof device);
    fuzz_device_fields(draw, &device);
    device.device = (uint8_t)(fiscal_fuzz_pick(draw, 8) == 0 ? fiscal_fuzz_pick(draw, 256) : 1u + fiscal_fuzz_pick(draw, 4));
    put_record(record, BOOKS_FISCAL_DEVICE_SET, &device, sizeof device);
}

static void stored_report(fuzz_draw *draw, fuzz_record *record) {
    books_fiscal_report_set report;
    memset(&report, 0, sizeof report);
    fuzz_report_fields(draw, &report);
    put_record(record, BOOKS_FISCAL_REPORT_SET, &report, sizeof report);
}

static void stored_month(fuzz_draw *draw, fuzz_record *record, uint16_t kind) {
    books_monthend_closed closed;
    memset(&closed, 0, sizeof closed);
    closed.month_day = fiscal_fuzz_pick(draw, 4) == 0 ? (int32_t)fiscal_fuzz_pick(draw, UINT32_MAX) : fiscal_fuzz_month(draw);
    closed.person = BENCH_PERSON;
    put_record(record, kind, &closed, kind == BOOKS_MONTHEND_CLOSED ? sizeof closed : sizeof(books_monthend_reopened));
}

void fiscal_fuzz_stored(const uint8_t *seed, fuzz_record *record) {
    fuzz_draw draw = fuzz_start(seed);
    uint32_t choice = fiscal_fuzz_pick(&draw, STORED_KINDS);
    books_fiscal_rejected rejected;
    memset(record, 0, sizeof *record);
    memset(&rejected, 0, sizeof rejected);
    if (choice < 4) {
        stored_device(&draw, record);
    } else if (choice < 8) {
        stored_report(&draw, record);
    } else if (choice == 8) {
        stored_month(&draw, record, fiscal_fuzz_pick(&draw, 3) == 0 ? BOOKS_MONTHEND_REOPENED : BOOKS_MONTHEND_CLOSED);
    } else {
        rejected.reason = (uint8_t)(1u + fiscal_fuzz_pick(&draw, BOOKS_FISCAL_REJECT_MAX));
        put_record(record, BOOKS_FISCAL_REJECTED, &rejected, sizeof rejected);
    }
}

static call_request fuzz_call(fuzz_draw *draw) {
    call_request call = fiscal_bench_call();
    switch (fiscal_fuzz_pick(draw, CALL_SPOILS)) {
    case 0: call.ticket.caller = (uint8_t)(fiscal_fuzz_pick(draw, 2) * 4u); break;
    case 1: call.address.slot = (uint16_t)(fiscal_fuzz_pick(draw, 2) * (CALL_SLOT_MAX + 1u)); break;
    case 2: call.address.system = (uint16_t)(fiscal_fuzz_pick(draw, 2) * (CALL_SYSTEM_MAX + 1u)); break;
    case 3: call.ticket.reserved = 1; break;
    case 4: call.ticket.tool = CALL_TOOL_MAX + 1u; break;
    case 5: call.args_bytes = CALL_ARGS_MAX + 1u; break;
    case 6: call.ticket.caller = CALL_CALLER_LOGGED; break;
    default: break;
    }
    return call;
}

static void request_fixed(fuzz_draw *draw, books_monthend_set_device *request) {
    if (fiscal_fuzz_pick(draw, 2) == 0) {
        request->vendor = 0;
        request->register_kind = 0;
        request->mirror = 0;
    }
    if (fiscal_fuzz_pick(draw, 2) == 0) {
        memset(request->serial, 0, sizeof request->serial);
        request->serial_len = 0;
        memset(request->memory, 0, sizeof request->memory);
        request->memory_len = 0;
    }
}

static void device_request(fuzz_draw *draw, fuzz_record *record) {
    static const uint8_t devices[] = {0, 0, 0, 1, 1, 2, 3, 8, 9, 200};
    books_fiscal_device_set fields;
    books_monthend_set_device request;
    memset(&fields, 0, sizeof fields);
    memset(&request, 0, sizeof request);
    fuzz_device_fields(draw, &fields);
    fields.reserved[0] = 0;
    memcpy((unsigned char *)&request + sizeof request.call, &fields, sizeof fields);
    request.call = fuzz_call(draw);
    request.device = devices[fiscal_fuzz_pick(draw, sizeof devices / sizeof devices[0])];
    request.given = (uint8_t)(fiscal_fuzz_pick(draw, 16) == 0 ? fiscal_fuzz_pick(draw, 256) : fiscal_fuzz_pick(draw, 16));
    if (request.device != 0) request_fixed(draw, &request);
    if (fiscal_fuzz_pick(draw, 32) == 0) request.reserved[fiscal_fuzz_pick(draw, sizeof request.reserved)] = 1;
    put_record(record, BOOKS_MONTHEND_SET_DEVICE, &request, sizeof request);
}

static void report_request(fuzz_draw *draw, fuzz_record *record) {
    books_fiscal_report_set fields;
    books_monthend_submit_fiscal_report request;
    memset(&fields, 0, sizeof fields);
    memset(&request, 0, sizeof request);
    fuzz_report_fields(draw, &fields);
    memcpy((unsigned char *)&request + sizeof request.call, &fields, sizeof fields);
    request.call = fuzz_call(draw);
    request.figures_given = (uint16_t)fiscal_fuzz_pick(draw, 1024);
    if (fiscal_fuzz_pick(draw, 32) == 0) request.reserved[fiscal_fuzz_pick(draw, sizeof request.reserved)] = 1;
    put_record(record, BOOKS_MONTHEND_SUBMIT_FISCAL_REPORT, &request, sizeof request);
}

void fuzz_input(const uint8_t *seed, fuzz_record *record) {
    fuzz_draw draw = fuzz_start(seed);
    memset(record, 0, sizeof *record);
    if (fiscal_fuzz_pick(&draw, 5) < 2) {
        device_request(&draw, record);
    } else {
        report_request(&draw, record);
    }
}
