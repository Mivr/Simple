#include "systems/money/books/fiscal/fiscal.h"
#include "tools/dump/new/money/src/dump_money_parts.h"

static const char *const amount_keys[BOOKS_AMOUNTS] = {"amount_1", "amount_2", "amount_3", "amount_4", "amount_5"};
static const char *const rate_keys[BOOKS_RATES] = {"rate_1", "rate_2", "rate_3", "rate_4"};

static void print_device(dump_new_writer *writer, const books_fiscal_device_set *device, uint32_t number) {
    dump_new_begin(writer, "books.device");
    dump_new_unsigned(writer, "id", number);
    dump_new_unsigned(writer, "register_kind", device->register_kind);
    dump_new_unsigned(writer, "pos_register", device->pos_register);
    dump_new_signed(writer, "from_day", device->from_day);
    dump_new_signed(writer, "to_day", device->to_day);
    dump_new_unsigned(writer, "vendor", device->vendor);
    dump_new_unsigned(writer, "mirror", device->mirror);
    dump_new_string(writer, "serial", dump_money_bounded(device->serial, device->serial_len, BOOKS_SERIAL_MAX));
    dump_new_string(writer, "memory", dump_money_bounded(device->memory, device->memory_len, BOOKS_MEMORY_MAX));
    dump_new_string(writer, "label", dump_money_bounded(device->label, device->label_len, BOOKS_DEVICE_LABEL_MAX));
    dump_new_end(writer);
}

static void report_codes(dump_new_writer *writer, const books_fiscal_report_set *report) {
    dump_new_signed(writer, "month", report->month_day);
    dump_new_unsigned(writer, "device", report->device);
    dump_new_unsigned(writer, "kind", report->kind);
    dump_new_unsigned(writer, "currency", report->currency);
    dump_new_unsigned(writer, "source", report->source);
    dump_new_unsigned(writer, "file", report->file);
    dump_new_unsigned(writer, "first_z", report->first_z);
    dump_new_unsigned(writer, "last_z", report->last_z);
    dump_new_unsigned(writer, "flags", report->flags);
    dump_new_unsigned(writer, "review", report->review);
    dump_new_unsigned(writer, "z_count", report->z_count);
}

static void print_report(dump_new_writer *writer, const books_fiscal_report_set *report) {
    dump_new_begin(writer, "books.report");
    report_codes(writer, report);
    for (size_t index = 0; index < BOOKS_AMOUNTS; index++) dump_new_signed(writer, amount_keys[index], report->amounts[index]);
    for (size_t index = 0; index < BOOKS_RATES; index++) dump_new_unsigned(writer, rate_keys[index], report->rates[index]);
    dump_new_end(writer);
}

void dump_money_fiscal(dump_new_writer *writer) {
    const fiscal_book *book = dump_new_state_of(writer, "books.fiscal", sizeof(fiscal_book));
    size_t devices;
    size_t reports;
    if (book == NULL) return;
    devices = dump_money_clamp(book->n_devices, FISCAL_DEVICES_CAP);
    reports = dump_money_clamp(book->n_reports, FISCAL_REPORTS_CAP);
    for (uint32_t number = 1; number <= devices; number++) print_device(writer, &book->devices[number - 1u], number);
    for (size_t index = 0; index < reports && dump_new_status(writer) == DUMP_NEW_OK; index++) print_report(writer, &book->reports[index]);
    dump_new_begin(writer, "books.fiscal_counts");
    dump_new_unsigned(writer, "devices", book->n_devices);
    dump_new_unsigned(writer, "reports", book->n_reports);
    dump_new_unsigned(writer, "rejected", book->n_rejected);
    dump_new_end(writer);
}
