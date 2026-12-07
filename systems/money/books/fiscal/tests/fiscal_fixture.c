#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/fiscal/tests/fiscal_bench.h"

enum { SIXTH = 6, HALF_SIXTH = 3, RATE_NINE = 900 };

static const char memory_text[] = "50000101";
static const char reopen_note[] = "Late Z report found";
static const uint8_t zero_reserved[8];
static money_sales_shared_state sales_state;

int32_t bench_month(const char *text) {
    int32_t month_first = 0;
    if (!eutime_month_from_text(core_str_from_cstr(text), &month_first)) return 0;
    return month_first;
}

int32_t fiscal_bench_day(const char *text) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(text), &day)) return 0;
    return day;
}

void fiscal_bench_text(char *field, size_t capacity, uint8_t *length, const char *text) {
    size_t size = strlen(text);
    if (size > capacity) size = capacity;
    memset(field, 0, capacity);
    memcpy(field, text, size);
    *length = (uint8_t)size;
}

books_fiscal_device_set bench_device(const bench_spec *spec) {
    books_fiscal_device_set device;
    memset(&device, 0, sizeof device);
    device.register_kind = spec->register_kind;
    device.mirror = spec->mirror;
    device.pos_register = spec->mirror == BOOKS_MIRROR_POS ? BENCH_POS_REGISTER : 0;
    device.vendor = spec->mirror == BOOKS_MIRROR_POS ? BOOKS_VENDOR_DAISY : BOOKS_VENDOR_DATECS;
    device.from_day = spec->from_day;
    fiscal_bench_text(device.label, sizeof device.label, &device.label_len, spec->label);
    fiscal_bench_text(device.serial, sizeof device.serial, &device.serial_len, spec->serial);
    fiscal_bench_text(device.memory, sizeof device.memory, &device.memory_len, memory_text);
    return device;
}

bench_where bench_at_month(uint8_t device, int32_t month_day, uint8_t source) {
    bench_where where = {.device = device, .source = source, .month_day = month_day};
    return where;
}

static books_fiscal_report_set report_of(bench_where where, uint8_t kind) {
    books_fiscal_report_set report;
    memset(&report, 0, sizeof report);
    report.device = where.device;
    report.kind = kind;
    report.currency = FISCAL_EURO;
    report.month_day = where.month_day;
    report.source = where.source;
    report.file = where.source == BOOKS_REPORT_PRINTED ? (uint32_t)(BENCH_FILE_BASE + where.device * 2u + kind) : 0;
    return report;
}

books_fiscal_report_set bench_payments(bench_where where, int64_t cash, int64_t card) {
    books_fiscal_report_set report = report_of(where, BOOKS_REPORT_PAYMENTS);
    report.amounts[FISCAL_PAY_CASH] = cash;
    report.amounts[FISCAL_PAY_CARD] = card;
    report.amounts[FISCAL_PAY_TOTAL] = cash + card;
    return report;
}

books_fiscal_report_set bench_vat(bench_where where, int64_t group_a, int64_t group_b) {
    books_fiscal_report_set report = report_of(where, BOOKS_REPORT_VAT);
    report.amounts[FISCAL_GROUP_A] = group_a;
    report.amounts[FISCAL_GROUP_B] = group_b;
    report.amounts[FISCAL_VAT_TOTAL] = (group_b + HALF_SIXTH) / SIXTH;
    report.rates[FISCAL_GROUP_B] = FISCAL_RATE_STANDARD;
    report.rates[FISCAL_GROUP_V] = FISCAL_RATE_STANDARD;
    report.rates[FISCAL_GROUP_G] = RATE_NINE;
    return report;
}

void bench_z(books_fiscal_report_set *report, uint32_t first_z, uint32_t last_z, uint8_t z_count) {
    report->first_z = first_z;
    report->last_z = last_z;
    report->z_count = z_count;
}

fiscal_key bench_key(uint8_t device, uint8_t kind, int32_t month_day, uint8_t source) {
    fiscal_key key = {.month_day = month_day, .currency = FISCAL_EURO, .device = device, .kind = kind,
                      .source = source};
    return key;
}

const books_fiscal_report_set *fiscal_bench_report(const fiscal_key *key) {
    return fiscal_report(fiscal_bench_book(), key);
}

call_request fiscal_bench_call(void) {
    call_request call = {.ticket = {.conn = 7, .person = BENCH_PERSON, .tool = BENCH_TOOL,
                                    .caller = CALL_CALLER_PERSON},
                         .starts = 1, .address = {.system = BENCH_SYSTEM, .slot = BENCH_SLOT}};
    return call;
}

books_monthend_set_device bench_set_request(const books_fiscal_device_set *device) {
    books_monthend_set_device request;
    memset(&request, 0, sizeof request);
    request.call = fiscal_bench_call();
    request.device = device->device;
    request.register_kind = device->register_kind;
    request.pos_register = device->pos_register;
    request.from_day = device->from_day;
    request.to_day = device->to_day;
    request.vendor = device->vendor;
    request.mirror = device->mirror;
    memcpy(request.serial, device->serial, sizeof request.serial);
    memcpy(request.memory, device->memory, sizeof request.memory);
    memcpy(request.label, device->label, sizeof request.label);
    request.serial_len = device->serial_len;
    request.memory_len = device->memory_len;
    request.label_len = device->label_len;
    request.given = device->device == 0 ? 0 : BOOKS_DEVICE_GIVEN_ALL;
    if (memcmp(device->reserved, zero_reserved, sizeof device->reserved) != 0) request.reserved[0] = 1;
    return request;
}

books_monthend_submit_fiscal_report bench_submit_request(const books_fiscal_report_set *report) {
    books_monthend_submit_fiscal_report request;
    memset(&request, 0, sizeof request);
    request.call = fiscal_bench_call();
    request.device = report->device;
    request.kind = report->kind;
    request.currency = report->currency;
    request.month_day = report->month_day;
    request.file = report->file;
    request.first_z = report->first_z;
    request.last_z = report->last_z;
    request.flags = report->flags;
    request.review = report->review;
    request.source = report->source;
    request.z_count = report->z_count;
    memcpy(request.amounts, report->amounts, sizeof request.amounts);
    memcpy(request.rates, report->rates, sizeof request.rates);
    request.figures_given = BOOKS_FIGURES_GIVEN_ALL;
    return request;
}

static uint8_t outcome_after(evtest_rc sent, uint16_t fact) {
    books_answered answered = fiscal_bench_answered();
    uint32_t outputs = fiscal_bench_outputs();
    if (sent != EVTEST_OK) return BENCH_STEP_FAILED;
    if (answered.outcome == BOOKS_OUTCOME_UNCHANGED && outputs == 1) return BENCH_NOTHING;
    if (answered.outcome == BOOKS_OUTCOME_DONE && outputs == 2 && fiscal_bench_kind(0) == fact) return BENCH_ACCEPTED;
    if (answered.outcome == BOOKS_OUTCOME_REFUSED && outputs == 2 && fiscal_bench_rejected().reason == answered.reason) {
        return answered.reason;
    }
    return BENCH_ODD;
}

uint8_t bench_device_outcome(const books_fiscal_device_set *device) {
    books_monthend_set_device request = bench_set_request(device);
    evtest_rc sent = fiscal_bench_send(BOOKS_MONTHEND_SET_DEVICE, &request, sizeof request);
    return outcome_after(sent, BOOKS_FISCAL_DEVICE_SET);
}

uint8_t bench_report_outcome(const books_fiscal_report_set *report) {
    books_monthend_submit_fiscal_report request = bench_submit_request(report);
    evtest_rc sent = fiscal_bench_send(BOOKS_MONTHEND_SUBMIT_FISCAL_REPORT, &request, sizeof request);
    return outcome_after(sent, BOOKS_FISCAL_REPORT_SET);
}

bool bench_add_device(const books_fiscal_device_set *device) {
    return bench_device_outcome(device) == BENCH_ACCEPTED;
}

bool bench_put_report(const books_fiscal_report_set *report) {
    return bench_report_outcome(report) == BENCH_ACCEPTED;
}

bool bench_close_month(int32_t month_first) {
    books_monthend_closed closed;
    memset(&closed, 0, sizeof closed);
    closed.month_day = month_first;
    closed.person = BENCH_PERSON;
    return fiscal_bench_fold(BOOKS_MONTHEND_CLOSED, &closed, sizeof closed);
}

bool fiscal_bench_reopen_month(int32_t month_first) {
    books_monthend_reopened reopened;
    memset(&reopened, 0, sizeof reopened);
    reopened.month_day = month_first;
    reopened.person = BENCH_PERSON;
    memcpy(reopened.note, reopen_note, sizeof reopen_note - 1u);
    return fiscal_bench_fold(BOOKS_MONTHEND_REOPENED, &reopened, sizeof reopened);
}

money_sales_shared_sales *fiscal_bench_sales(void) {
    return &sales_state.sales;
}

void bench_sales_reset(void) {
    memset(&sales_state, 0, sizeof sales_state);
}

money_sales_receipt fiscal_bench_sale(uint32_t receipt, int32_t night, uint8_t reg, int32_t card_cents) {
    money_sales_receipt sale;
    memset(&sale, 0, sizeof sale);
    sale.receipt = receipt;
    sale.night = night;
    sale.complete_utc = eutime_night_start_utc(night, FISCAL_UTC_OFFSET_S) + BENCH_EVENING_S;
    sale.card_cents = card_cents;
    sale.reg = reg;
    sale.status = MONEY_RECEIPT_COMPLETE;
    sale.kind = MONEY_RECEIPT_SALE;
    return sale;
}

void fiscal_bench_sale_at(money_sales_receipt *sale, int64_t after_start_s) {
    sale->complete_utc = eutime_night_start_utc(sale->night, FISCAL_UTC_OFFSET_S) + after_start_s;
}

bool bench_put_sale(const money_sales_receipt *receipt) {
    const ev_selector *selector = &money_sales_shared_module.selectors[0];
    ev_head head = {.len = sizeof *receipt, .kind = MONEY_SALES_RECEIPT_SET, .seq = 1, .time_us = bench_now_us()};
    _Alignas(8) unsigned char bytes[sizeof *receipt];
    memcpy(bytes, receipt, sizeof bytes);
    for (uint32_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind != MONEY_SALES_RECEIPT_SET) continue;
        selector->folds[index].fold(&sales_state.sales, &head, bytes);
        return money_sales_shared_receipt(&sales_state.sales, receipt->receipt) != NULL;
    }
    return false;
}
