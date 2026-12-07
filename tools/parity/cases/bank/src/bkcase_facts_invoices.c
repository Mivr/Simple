#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/invoices/invoices/invoices.h"
#include "tools/parity/cases/bank/bkcase_facts.h"

enum { DAY_S = 86400, CONFIDENCE = 90, SIZE_BASE = 20000, HUNDRED = 10000, LIGHTS = 2550, BYTE_BITS = 8, CHECKSUM_STEP = 4 };

static const char path_text[] = "Invoices/2026-11/example-invoice.pdf";
static const char drive_text[] = "1ExampleDriveFileIdForTestsOnly_0123";
static const char ice_iban[] = "BG95EXMP12341012345678";
static const char other_iban[] = "BG15XMPL98765432109876";

typedef struct invoice_row {
    int32_t gross_cents;
    const char *iban;
    uint8_t kind;
    uint8_t flags;
} invoice_row;

static const invoice_row rows[] = {
    {0, NULL, 0, 0},
    {HUNDRED, ice_iban, INVOICES_KIND_CREDIT_NOTE, 0},
    {HUNDRED, ice_iban, INVOICES_KIND_INVOICE, 0},
    {HUNDRED, NULL, INVOICES_KIND_INVOICE, 0},
    {HUNDRED, other_iban, INVOICES_KIND_INVOICE, 0},
    {HUNDRED, ice_iban, INVOICES_KIND_INVOICE, INVOICES_FLAG_PRINTED_PAID},
    {HUNDRED, ice_iban, INVOICES_KIND_INVOICE, 0},
    {HUNDRED, ice_iban, INVOICES_KIND_INVOICE, 0},
    {HUNDRED, ice_iban, INVOICES_KIND_INVOICE, 0},
    {LIGHTS, ice_iban, INVOICES_KIND_INVOICE, 0},
};

static bool put_text(bkcase_target *target, uint32_t number, uint8_t field, const char *text) {
    bkcase_text_ref ref = {INVOICES_TEXT_SET, number, field, text};
    return bkcase_target_text(target, &ref);
}

static bool put_file(bkcase_target *target, uint32_t number) {
    invoices_file_t file;
    int64_t seen = bkcase_local("2026-11-30", 14, 30) - 3 * DAY_S;
    memset(&file, 0, sizeof file);
    file.invoice = number;
    file.size = SIZE_BASE + number;
    file.seen_utc = seen;
    file.modified_utc = seen - 3600;
    for (size_t position = 0; position < INVOICES_CHECKSUM_BYTES; position++) {
        file.checksum[position] = (uint8_t)((number >> (BYTE_BITS * (position % CHECKSUM_STEP))) ^ (0x3Cu + position));
    }
    file.mime = INVOICES_MIME_PDF;
    file.path_len = (uint8_t)strlen(path_text);
    file.drive_id_len = (uint8_t)strlen(drive_text);
    bkcase_target_group(target);
    return bkcase_target_put(target, INVOICES_FILE_ADDED, &file, sizeof file) && put_text(target, number, INVOICES_FIELD_PATH, path_text) &&
           put_text(target, number, INVOICES_FIELD_DRIVE_ID, drive_text);
}

static invoices_reading_t reading_of(uint32_t number, const invoice_row *row) {
    invoices_reading_t reading;
    int32_t today = eutime_local_day(bkcase_local("2026-11-30", 14, 30), CLUB_UTC_OFFSET_S);
    memset(&reading, 0, sizeof reading);
    reading.invoice = number;
    reading.issued_day = today - 10;
    reading.tax_day = today - 10;
    reading.due_day = today + 5;
    reading.vat_cents = row->gross_cents / 6;
    reading.net_cents = row->gross_cents - reading.vat_cents;
    reading.gross_cents = row->gross_cents;
    reading.currency = INVOICES_CURRENCY_EUR;
    reading.outcome = INVOICES_READ;
    reading.kind = row->kind;
    reading.method = INVOICES_METHOD_BANK;
    reading.flags = row->flags;
    reading.codes = row->iban != NULL ? (uint16_t)(1u << (INVOICES_FIELD_IBAN - 1u)) : 0;
    memset(reading.confidence, CONFIDENCE, sizeof reading.confidence);
    return reading;
}

static bool put_reading(bkcase_target *target, uint32_t number, const invoice_row *row) {
    invoices_reading_t reading = reading_of(number, row);
    bkcase_target_group(target);
    if (!bkcase_target_put(target, INVOICES_READING_SET, &reading, sizeof reading)) {
        return false;
    }
    return row->iban == NULL || put_text(target, number, INVOICES_FIELD_IBAN, row->iban);
}

bool bkcase_facts_invoices(bkcase_target *target) {
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        uint32_t number = (uint32_t)index + 1u;
        if (!put_file(target, number) || (rows[index].gross_cents != 0 && !put_reading(target, number, &rows[index]))) {
            return false;
        }
    }
    return true;
}
