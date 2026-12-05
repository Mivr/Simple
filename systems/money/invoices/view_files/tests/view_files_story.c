#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/invoices/view_files/tests/view_files_bench.h"

static const char primary_supplier[] = "\xD0\x9F\xD1\x80\xD0\xB8\xD0\xBC\xD0\xB5\xD1\x80\xD0\xBD\xD0\xB0 "
                                       "\xD0\xA2\xD1\x8A\xD1\x80\xD0\xB3\xD0\xBE\xD0\xB2\xD0\xB8\xD1\x8F \xD0\x9E\xD0\x9E\xD0\x94";
static const uint8_t lemon_confidence[INVOICES_FIELDS] = {93, 97, 0, 0, 0, 95, 98, 98, 0, 96, 96, 99, 99, 94, 99, 91};
static const uint8_t primary_confidence[INVOICES_FIELDS] = {96, 99, 99, 84, 97, 99, 98, 95, 93, 97, 97, 99, 99, 92, 99, 90};

static bool lemon_invoice(void) {
    vfb_file file = {.seed = 0, .path = "2026/2026-11/purchases/scan_20261120_163000.pdf",
                     .drive_id = "1Exmpl0Fi1e0000000000000000000C03", .modified_utc = vfb_local("2026-11-20", 16, 31),
                     .md5 = "7eb7234657a05fb5e19cd82c552d9a45", .size = 95211};
    uint32_t invoice;
    vfb_reading reading;
    invoice = vfb_add_file(&file);
    if (invoice != 380u) return false;
    reading = vfb_reading_of(invoice, "175032867", "2026-11-20", 4530);
    reading.supplier = "Lemon Stall EOOD";
    reading.number = "81";
    reading.tax_day = reading.issued_day;
    reading.net_cents = 3775;
    reading.vat_cents = 755;
    reading.method = INVOICES_METHOD_CASH;
    for (size_t index = 0; index < INVOICES_FIELDS; index++) reading.confidence[index] = lemon_confidence[index];
    return vfb_read(&reading);
}

static bool first_part(void) {
    vfb_set_now(vfb_local("2026-12-01", 8, 0));
    if (!vfb_seed_people() || !vfb_fillers(379) || !lemon_invoice() || !vfb_fillers(31)) return false;
    return vfb_invoices()->n_records == 411u;
}

static bool primary_invoice(void) {
    vfb_file file = {.seed = 0, .path = "inbox/scan_20261203_101500.pdf", .drive_id = "1Exmpl0Fi1e0000000000000000000A01",
                     .modified_utc = 1796292900,
                     .md5 = "fd48da544e5a7e0b8d565c56f35ff65d", .size = 218344};
    vfb_reading reading;
    uint32_t invoice;
    vfb_set_now(vfb_local("2026-12-03", 10, 17));
    invoice = vfb_add_file(&file);
    if (invoice != 412u) return false;
    vfb_set_now(vfb_local("2026-12-03", 10, 20));
    reading = vfb_reading_of(invoice, "204123454", "2026-12-02", 43738);
    reading.supplier = primary_supplier;
    reading.number = "0000004711";
    reading.vat_no = "BG204123454";
    reading.iban = "BG31XMPL96611012345678";
    reading.bic = "XMPLBGSF";
    reading.tax_day = reading.issued_day;
    reading.due_day = vfb_day("2026-12-16");
    reading.net_cents = 36448;
    reading.vat_cents = 7290;
    reading.method = INVOICES_METHOD_BANK;
    reading.flags = INVOICES_FLAG_CLAUDE;
    reading.review = 1u << 3;
    for (size_t index = 0; index < INVOICES_FIELDS; index++) reading.confidence[index] = primary_confidence[index];
    return vfb_read(&reading);
}

bool vfb_story_until_412(void) {
    return first_part() && primary_invoice();
}

static bool second_invoice(void) {
    vfb_reading reading = vfb_reading_of(431, "204123454", "2026-12-09", 88491);
    reading.supplier = primary_supplier;
    reading.number = "0000004790";
    reading.iban = "BG31XMPL96611012345678";
    reading.due_day = vfb_day("2026-12-23");
    reading.net_cents = 73743;
    reading.vat_cents = 14748;
    reading.method = INVOICES_METHOD_BANK;
    return vfb_fillers(19) && vfb_read(&reading);
}

static bool payments_and_files(void) {
    vfb_file scan = {.seed = 0, .path = "inbox/scan_20261205_091000.pdf", .drive_id = "1Exmpl0Fi1e0000000000000000000D04",
                     .md5 = "c7382ce3941a33090ca32cf0dfe4ce2e", .size = 230117};
    for (uint32_t index = 0; index < 6u; index++) {
        if (vfb_request(MONEY_BANK_REQUESTED) == 0u) return false;
    }
    if (vfb_request(MONEY_BANK_REQUESTED) != 7u || !vfb_pay(431, INVOICES_PAID_BY_REQUEST, 7, NULL) || !vfb_fillers(1)) {
        return false;
    }
    vfb_set_now(vfb_local("2026-12-05", 9, 12));
    return vfb_add_file(&scan) == 433u;
}

static bool cash_entries(void) {
    vfb_cash_entry lemon = {.night = 0, .cents = 4530, .direction = LEDGER_SHARED_OUT, .kind = LEDGER_SHARED_KIND_EXPENSE,
                            .counterparty = "Lemon Stall"};
    lemon.night = vfb_day("2026-11-20");
    for (uint32_t index = 0; index < 511u; index++) {
        vfb_cash_entry filler = {.night = vfb_day("2026-10-01"), .cents = 100 + (int32_t)index, .direction = LEDGER_SHARED_IN,
                                 .kind = LEDGER_SHARED_KIND_INCOME, .counterparty = "Bar"};
        if (vfb_cash(&filler) == 0u) return false;
    }
    return vfb_cash(&lemon) == 512u;
}

bool vfb_story(void) {
    vfb_correction correction = {.invoice = 412, .fields = 1u << 3, .iban = "BG31XMPL96611012345678"};
    if (!vfb_story_until_412()) return false;
    vfb_set_now(vfb_local("2026-12-03", 10, 20));
    if (!second_invoice()) return false;
    if (!payments_and_files() || !cash_entries()) return false;
    vfb_set_now(vfb_local("2026-12-20", 9, 0));
    return vfb_correct(&correction);
}
