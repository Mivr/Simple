#include "systems/club/books/fiscal/fiscal.h"
#include "tools/dump/old/src/dump_old_books.h"
#include "tools/dump/old/src/dump_old_walk.h"

static const char *const amount_keys[FISCAL_AMOUNTS] = {"amount_1", "amount_2", "amount_3", "amount_4", "amount_5"};
static const char *const rate_keys[FISCAL_RATES] = {"rate_1", "rate_2", "rate_3", "rate_4"};

static void print_device(dump_old_writer *writer, const fiscal_device_t *device, uint32_t number) {
    dump_old_begin(writer, "books.device");
    dump_old_unsigned(writer, "id", number);
    dump_old_unsigned(writer, "register_kind", device->register_kind);
    dump_old_unsigned(writer, "pos_register", device->pos_register);
    dump_old_signed(writer, "from_day", device->from_day);
    dump_old_signed(writer, "to_day", device->to_day);
    dump_old_unsigned(writer, "vendor", device->vendor);
    dump_old_unsigned(writer, "mirror", device->mirror);
    dump_old_string(writer, "serial", (core_str_t){device->serial, dump_old_clamp(device->serial_len, FISCAL_SERIAL_MAX)});
    dump_old_string(writer, "memory", (core_str_t){device->memory, dump_old_clamp(device->memory_len, FISCAL_MEMORY_MAX)});
    dump_old_string(writer, "label", (core_str_t){device->label, dump_old_clamp(device->label_len, FISCAL_LABEL_MAX)});
    dump_old_end(writer);
}

static void print_report(dump_old_writer *writer, const fiscal_report_t *report) {
    dump_old_begin(writer, "books.report");
    dump_old_signed(writer, "month", report->month_day);
    dump_old_unsigned(writer, "device", report->device);
    dump_old_unsigned(writer, "kind", report->kind);
    dump_old_unsigned(writer, "currency", report->currency);
    dump_old_unsigned(writer, "source", report->source);
    dump_old_unsigned(writer, "file", report->file);
    dump_old_unsigned(writer, "first_z", report->first_z);
    dump_old_unsigned(writer, "last_z", report->last_z);
    dump_old_unsigned(writer, "flags", report->flags);
    dump_old_unsigned(writer, "review", report->review);
    dump_old_unsigned(writer, "z_count", report->z_count);
    for (size_t index = 0; index < FISCAL_AMOUNTS; index++) dump_old_signed(writer, amount_keys[index], report->amounts[index]);
    for (size_t index = 0; index < FISCAL_RATES; index++) dump_old_unsigned(writer, rate_keys[index], report->rates[index]);
    dump_old_end(writer);
}

static void print_fiscal(dump_old_writer *writer, const fiscal_slice_t *slice) {
    size_t devices = dump_old_clamp(slice->n_devices, FISCAL_DEVICES_CAP);
    size_t reports = dump_old_clamp(slice->n_reports, FISCAL_REPORTS_CAP);
    for (uint32_t number = 1; number <= devices; number++) print_device(writer, &slice->devices[number - 1u], number);
    for (size_t index = 0; index < reports && dump_old_status(writer) == DUMP_OLD_OK; index++) print_report(writer, &slice->reports[index]);
    dump_old_begin(writer, "books.fiscal_counts");
    dump_old_unsigned(writer, "devices", slice->n_devices);
    dump_old_unsigned(writer, "reports", slice->n_reports);
    dump_old_unsigned(writer, "rejected", slice->n_rejected);
    dump_old_end(writer);
}

void dump_old_books(dump_old_writer *writer) {
    const bankbook_slice_t *bank = dump_old_slice(writer, BANKBOOK_SLICE, sizeof(bankbook_slice_t));
    const recon_slice_t *recon = dump_old_slice(writer, RECON_SLICE, sizeof(recon_slice_t));
    const fiscal_slice_t *fiscal = dump_old_slice(writer, FISCAL_SLICE, sizeof(fiscal_slice_t));
    if (bank == NULL || recon == NULL || fiscal == NULL) return;
    dump_old_books_bank(writer, bank);
    dump_old_books_recon(writer, recon);
    print_fiscal(writer, fiscal);
}
