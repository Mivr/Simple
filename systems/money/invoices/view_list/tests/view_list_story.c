#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/invoices/view_list/tests/view_list_bench.h"

static const char primary_supplier[] = "\xD0\x9F\xD1\x80\xD0\xB8\xD0\xBC\xD0\xB5\xD1\x80\xD0\xBD\xD0\xB0 "
                                       "\xD0\xA2\xD1\x8A\xD1\x80\xD0\xB3\xD0\xBE\xD0\xB2\xD0\xB8\xD1\x8F \xD0\x9E\xD0\x9E\xD0\x94";
static const uint8_t lemon_confidence[INVOICES_FIELDS] = {93, 97, 0, 0, 0, 95, 98, 98, 0, 96, 96, 99, 99, 94, 99, 91};
static const uint8_t primary_confidence[INVOICES_FIELDS] = {96, 99, 99, 84, 97, 99, 98, 95, 93, 97, 97, 99, 99, 92, 99, 90};

static bool lemon_invoice(void) {
    vlb_file file = {.seed = 0, .path = "2026/2026-11/purchases/scan_20261120_163000.pdf",
                     .drive_id = "1Exmpl0Fi1e0000000000000000000C03", .modified_utc = vlb_local("2026-11-20", 16, 31),
                     .md5 = "7eb7234657a05fb5e19cd82c552d9a45", .size = 95211};
    uint32_t invoice;
    vlb_reading reading;
    invoice = vlb_add_file(&file);
    if (invoice != 380u) return false;
    reading = vlb_reading_of(invoice, "175032867", "2026-11-20", 4530);
    reading.supplier = "Lemon Stall EOOD";
    reading.number = "81";
    reading.tax_day = reading.issued_day;
    reading.net_cents = 3775;
    reading.vat_cents = 755;
    reading.method = INVOICES_METHOD_CASH;
    for (size_t index = 0; index < INVOICES_FIELDS; index++) reading.confidence[index] = lemon_confidence[index];
    return vlb_read(&reading);
}

static bool first_part(void) {
    vlb_set_now(vlb_local("2026-12-01", 8, 0));
    if (!vlb_seed_people() || !vlb_fillers(379) || !lemon_invoice() || !vlb_fillers(31)) return false;
    return vlb_invoices()->n_records == 411u;
}

static bool primary_invoice(void) {
    vlb_file file = {.seed = 0, .path = "inbox/scan_20261203_101500.pdf", .drive_id = "1Exmpl0Fi1e0000000000000000000A01",
                     .modified_utc = 1796292900,
                     .md5 = "fd48da544e5a7e0b8d565c56f35ff65d", .size = 218344};
    vlb_reading reading;
    uint32_t invoice;
    vlb_set_now(vlb_local("2026-12-03", 10, 17));
    invoice = vlb_add_file(&file);
    if (invoice != 412u) return false;
    vlb_set_now(vlb_local("2026-12-03", 10, 20));
    reading = vlb_reading_of(invoice, "204123454", "2026-12-02", 43738);
    reading.supplier = primary_supplier;
    reading.number = "0000004711";
    reading.vat_no = "BG204123454";
    reading.iban = "BG31XMPL96611012345678";
    reading.bic = "XMPLBGSF";
    reading.tax_day = reading.issued_day;
    reading.due_day = vlb_day("2026-12-16");
    reading.net_cents = 36448;
    reading.vat_cents = 7290;
    reading.method = INVOICES_METHOD_BANK;
    reading.flags = INVOICES_FLAG_CLAUDE;
    reading.review = 1u << 3;
    for (size_t index = 0; index < INVOICES_FIELDS; index++) reading.confidence[index] = primary_confidence[index];
    return vlb_read(&reading);
}

bool vlb_story_until_412(void) {
    return first_part() && primary_invoice();
}

static bool second_invoice(void) {
    vlb_reading reading = vlb_reading_of(431, "204123454", "2026-12-09", 88491);
    reading.supplier = primary_supplier;
    reading.number = "0000004790";
    reading.iban = "BG31XMPL96611012345678";
    reading.due_day = vlb_day("2026-12-23");
    reading.net_cents = 73743;
    reading.vat_cents = 14748;
    reading.method = INVOICES_METHOD_BANK;
    return vlb_fillers(19) && vlb_read(&reading);
}

static bool payments_and_files(void) {
    vlb_file scan = {.seed = 0, .path = "inbox/scan_20261205_091000.pdf", .drive_id = "1Exmpl0Fi1e0000000000000000000D04",
                     .md5 = "c7382ce3941a33090ca32cf0dfe4ce2e", .size = 230117};
    for (uint32_t index = 0; index < 6u; index++) {
        if (vlb_request(MONEY_BANK_REQUESTED) == 0u) return false;
    }
    if (vlb_request(MONEY_BANK_REQUESTED) != 7u || !vlb_pay(431, INVOICES_PAID_BY_REQUEST, 7, NULL) || !vlb_fillers(1)) {
        return false;
    }
    vlb_set_now(vlb_local("2026-12-05", 9, 12));
    return vlb_add_file(&scan) == 433u;
}

static bool cash_entries(void) {
    vlb_cash_entry lemon = {.night = 0, .cents = 4530, .direction = LEDGER_SHARED_OUT, .kind = LEDGER_SHARED_KIND_EXPENSE,
                            .counterparty = "Lemon Stall"};
    lemon.night = vlb_day("2026-11-20");
    for (uint32_t index = 0; index < 511u; index++) {
        vlb_cash_entry filler = {.night = vlb_day("2026-10-01"), .cents = 100 + (int32_t)index, .direction = LEDGER_SHARED_IN,
                                 .kind = LEDGER_SHARED_KIND_INCOME, .counterparty = "Bar"};
        if (vlb_cash(&filler) == 0u) return false;
    }
    return vlb_cash(&lemon) == 512u;
}

bool vlb_story(void) {
    vlb_correction correction = {.invoice = 412, .fields = 1u << 3, .iban = "BG31XMPL96611012345678"};
    if (!vlb_story_until_412()) return false;
    vlb_set_now(vlb_local("2026-12-03", 10, 20));
    if (!second_invoice()) return false;
    if (!payments_and_files() || !cash_entries()) return false;
    vlb_set_now(vlb_local("2026-12-20", 9, 0));
    return vlb_correct(&correction);
}
